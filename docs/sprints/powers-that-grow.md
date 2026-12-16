# Powers That Grow

Part of [the next level](the-next-level.md), Agency track, assignment 10. Playtest finding 4: "The player needs more meaningful ways to direct a society; mana builds up with nothing to spend it on."

The brief this sprint started from is in the history of this file (`powers-that-grow-kickoff.md` at `8f2267c`). Source commit: `8f2267c` (main), branch `t3/powers-that-grow-kickoff`. Built Dec 15, 2026 on Windows (MinGW), Godot 4.7.2. Not committed.

Connie's decision, asked at the start: the player may bring disease, both a **plague** and a **blight**, each rare and costly and previewed with who dies or loses and who is likely spared.

## The player experience

Mana keeps coming for the whole game. A village of a few hundred earns about what it did before, mostly from the moments in its history. A world of ten million earns 600 to 800 mana a century, against 0 to 15 before. Most of it is a yearly income that follows how many people the world holds and how well its poorest eat.

Prices follow what a power touches. Rain over a camp still costs 10. The same rain over a crowded valley costs 20 to 30, and a wet decade over a breadbasket of 1.7 million people costs 416. The dock labels each scaled price as its base with a `+` ("Rain 10+"). The preview names the real price and the people it is paid for.

Eight new powers sit in a second bank of slots, `Ctrl+1` to `Ctrl+8`, and in two new dock tabs, **Decades** and **Life**:

- a wet, dry, warm or cold decade;
- a great spring in dry country;
- a mountain pass opened or closed (`X` flips it);
- a plague or a blight on one place.

Each preview says who gains and who pays. Each use opens a record entry that follows what came of it.

## Earning

**Milestones that scale** (`mana_triggers()` in `society.cpp`, `season_powers()` in `powers.cpp`). The old list stopped at 200,000 people. The 50,000 and 200,000 marks became each order of magnitude:

| Milestone | Mana |
| --- | --- |
| 100,000 people | 25 |
| 1 million people | 40 |
| 10 million people | 60 |
| 100 million people | 90 |
| The first town | 15 |
| The first city | 25 |
| The first great city | 40 |
| Each new land of at least 1 million km² reached (not the homeland's) | 20 |

All of them are multiplied by the start's difficulty (`mana_scale`). The first harvest, the first river village, the first beyond the homeland, 1,000 and 10,000 people, hard times, a people of its own, trade and myth are unchanged.

**A yearly income** (`world_income()`), paid at each harvest:

`income = 0.3 × (people / 5,000)^0.4 × wellbeing × mana_scale`

`wellbeing = 0.4 + 0.6 × (½ × the poorest tenth's food for the year ahead + ½ × how secure food has been)`

These are the scoreboard's own measures. "How secure" is each place's seasons in a row without hunger, capped at 20, weighted by people. A hungry world still earns 40% of the full income, and suffering never earns more. The record notes the income once a century. The mana tooltip shows this year's income and what it rests on.

The income grows with people at the same exponent (0.4) as prices do. So the share of the world a player can touch in a century stays roughly constant from a few villages to millions.

## Prices

`price = base × (1 + people touched / 5,000)^0.4`, rounded to a tenth (`cost_scale`, `scaled_cost` in `powers.h`).

| People touched | Multiplier |
| --- | --- |
| none (a camp, empty land) | 1 |
| 5,000 | 1.32 |
| 100,000 (a town and its country) | 3.38 |
| 1 million (a province) | 8.37 |

- **Weather tools** count the people within their radius, those near the edge at less than full weight (`people_within`, `weather_cost`).
- **A spring** counts everyone it reaches, the losers too.
- **A pass** counts the people whose way changes and those around it.
- **A plague or blight** counts the first place, plus everyone in its way weighted by the chance it reaches them (below).

The river move, the land brush, salt and easing the ground keep their own prices. Each already depends on what it moves or how soon the event would come.

## The powers

Every power changes physical conditions only. What people do with them is theirs.

### Weather over years (`WeatherTool` 5 to 8)

They reuse the weather tools' machinery: the forecast, the wind turn, the echo downwind, the traces and the record.

| Power | Base price | Radius | Years | What it does |
| --- | --- | --- | --- | --- |
| A wet decade | 40 | 600 km | 10 | a third more rain; the air downwind is drier (a quarter of the effect) |
| A dry decade | 40 | 600 km | 10 | a third of the rain held back and +0.3 °C; it falls downwind |
| A warm decade | 35 | 700 km | 10 | +1.2 °C |
| A cold decade | 35 | 700 km | 10 | −1.2 °C |

No cloud is drawn for a decade: the season's rain map is not re-baked for ten years.

**Fix along the way:** a wet decade's echo used to carry a negative `rain_mm`. It now holds back a share of the rain downwind, as rain's echo does, and the climate test checks that no echo is negative.

### A great spring (tool 13, base 30)

Deep water rises in a district and runs to the sea or a lake as a river. The flow is 2 km³ a year, about 63 m³/s, the size of the largest karst springs on Earth.

- **Where:** only on land with under 900 mm of rain, where at most a stream of 0.5 km³ already runs, and away from other springs. There are 24 at most.
- **What it does:** it adds its water to the drainage along its course (`route_extra`), so the land along it farms more. It draws down the wells within 220 km by up to 12% of their dry fields' water.
- **The preview** lists who gains along the course and who loses their wells, with the food each place grows before and after.
- **After 20 years** the record says who lives along its water.

### A pass, opened or closed (tool 14, base 35)

A rockfall cleared or brought down in high, rough country, over 600 m or steeper than 12 m/km. It covers the district and its rough ring.

- **Opened**, crossing takes 0.35 of the days, but never under a quarter of a day. It works only where crossing takes at least 2.5 days.
- **Closed**, crossing takes three times as long. The latest pass at a district rules it.
- **The preview** searches the travel network before and after, and names the pairs of places whose way changes most ("11 days now, 7 days after").
- **After 20 years** the record counts the trade links crossing it and the peoples on them.

### Plague (tool 15, base 30)

A sickness on one place. It is sick for four seasons and loses 7%, 5%, 3% and 1% of its people. Towns lose 1.3 times that, cities 1.6, great cities 1.8, and mobile bands 0.6.

- **Spread:** each season, a sick place passes it along each trade link with chance `0.15 × e^(−days/25)`, and to each place within 140 km with chance 0.08. Each step from the first place is weaker by 0.55, and it goes no further than three steps.
- **Afterwards:** those it struck are spared another plague for 60 years. Only one plague runs at a time.
- **The preview** names the expected toll over every step, with the first step's places and their chances.
- **The record entry** keeps a running toll and closes with the dead and the places struck.

### Blight (tool 16, base 20)

It takes 45% of a farming place's crop for six seasons, and spreads to farms by the same rules as plague. The record counts the food lost. It is refused for places that don't farm.

### What was measured, and why the spread changed

The first spread values were 0.35 along links, 0.2 to neighbours and a fade of 0.75, with no step limit. On the planetwide save, a plague previewed at about 1,680 deaths killed **934,800 people in 1,291 places** for 47 mana. A blight cost 3.1 million people's food in 902 places. In a dense network each case passed the disease to more than one other.

With the values above and the three-step limit:

- **Plague:** about 60 places and 41,800 deaths expected, priced at 147. The run reached 108 places and 94,200 deaths.
- **Blight:** about 19 places and 11,700 people's food expected, priced at 43. The run reached 33 places and 21,200.

The outcome is a regional epidemic, but the single runs came out about 1.8 times the expectation. See [Left for later](#left-for-later).

## On the planetwide save

`powers_test.cpp` "each new power on a save (diagnostic)" loads the seed-1 year-1300 save. At that point it holds 7.5 million people in 2,200 places, 310 mana, and an income of 5.5 a year. The diagnostic gives itself 5,000 mana, uses each power once with its preview printed, runs 21 years and prints the record. The last run:

| Power | Where | Price (base, people touched) | Preview | The record, 20 years on |
| --- | --- | --- | --- | --- |
| Wet decade | the great river's valley of Ladai | 415.6 (40, 1.73 M) | 17,500 people's food more in the first year, 11 less | food for 262,900 people-years grown; 52,200 lost to floods; a river swelled into flood downstream |
| Dry decade | the river valley of Veipeipish | 305.5 (40, 0.80 M) | 9,790 people's food less, 2,540 more | 743,300 people's food lost; the held moisture fed 53,500 downwind |
| Warm decade | the river valley of Taidaveim | 393.3 (35, 2.11 M) | 3,890 people's food more | 34,600 people-years grown |
| Cold decade | the river valley of Pidash | 337.1 (35, 1.43 M) | "Little change to anyone's food" | no group's food changed |
| Spring | the dry plain of Paidipei | 196.0 (30, 0.54 M) | a river of 510 km; land for 5,660 more; the wells of 85 villages fall | 13 villages, 23,300 people, live along its water |
| Pass (open) | the river valley of Viteish | 71.5 (35, 25 k) | 7 districts, 3 days to cross now, 1 after; two pairs of places 3 to 4 days closer | 14 trade links cross it, all within one people |
| Plague | Kikadi, 10,500 people | 147.2 (30, 261 k) | 1,680 dead there, about 41,800 in all over about 60 places | 94,200 dead in 108 places; those struck spared |
| Blight | Padai | 42.8 (20, 28.5 k) | 1,310 people's food there, about 11,700 over about 19 farms | 21,200 people's food lost in 33 places |

With its own 310 mana, the player at year 1300 can afford:

- several rains over hungry valleys (15 to 30 each);
- a pass, a blight, a plague, or a decade over a smaller region;
- with about 70 years of income saved, one wet decade over a breadbasket.

**Fix along the way:** the planetwide record is full, and it drops its oldest closed entries. The plague's, blight's and pass's entries were dropped before the diagnostic could read them. `Society::add` now keeps the entries springs, passes and outbreaks point to, as it already did for weather traces. A test fills the record twice over and checks the plague's entry survives.

## The curves

`mana_curve_test.cpp` "mana curve over a long game (diagnostic)" plays 1,500 years at the fastest speed. Run it with `SOCIETAS_SEED`, `SOCIETAS_YEARS` and `SOCIETAS_POWERS` set and `--no-skip`.

**The player script:** once a season, it rains on the hungriest place for as long as it can pay the price there. The "before" runs used the same script on `8f2267c`, where rain costs a flat 10. With `SOCIETAS_POWERS=1`, it saves for a wet decade over the hungriest place, raining meanwhile only where a place has under half a year's food.

Mana earned per century (the after runs' share from the income in brackets):

| Year | Seed 1 before | Seed 1 after | Seed 22 before | Seed 22 after |
| --- | --- | --- | --- | --- |
| 100 | 50 | 63 (13) | 50 | 65 (15) |
| 200 | 25 | 65 (25) | 45 | 78 (33) |
| 300 | 15 | 45 (30) | 35 | 100 (55) |
| 400 | 35 | 72 (37) | 60 | 135 (85) |
| 500 | 30 | 68 (58) | 40 | 156 (126) |
| 600 | 35 | 186 (96) | 10 | 284 (204) |
| 700 | 35 | 130 (125) | 10 | 302 (297) |
| 800 | 10 | 170 (165) | 10 | 408 (398) |
| 900 | 0 | 264 (219) | 5 | 494 (489) |
| 1000 | 0 | 294 (294) | 10 | 565 (555) |
| 1100 | 5 | 417 (387) | 5 | 688 (618) |
| 1200 | 5 | 494 (474) | 5 | 683 (678) |
| 1300 | 10 | 576 (541) | 10 | 736 (721) |
| 1400 | 25 | 666 (586) | 15 | 783 (768) |
| 1500 | 15 | 697 (622) | 15 | 810 (800) |
| **Total** | **295** | **4,206 (3,671)** | **325** | **6,287 (5,842)** |

**Spending:** in every run the script spent almost everything it earned (it ended with 0 to 8 mana). Before, it cast 1 or 0 rains a century after year 800. After, it cast 15 to 68 a century at 13 to 20 mana each. Population at year 1500 was 11.2 M on seed 1 (11.2 M before) and 19.6 M on seed 22 (19.0 M before).

**With wet decades** (`SOCIETAS_POWERS=1`), seed 1 earned 5,025 and seed 22 earned 6,282. The script bought 2 to 4 decades in the first centuries and almost none later. A wet decade over the hungriest place in a crowded world costs more than a century's income. In a world of millions, the decade is a choice made a few times a game.

**Tuning:** no tuning rounds were needed. Neither end starves or floods. Early on, milestones still carry the player, as before, and the income adds 13 to 30 a century. Late, the income pays for a few dozen rains, or a province-sized act every one or two centuries.

**Runtime:** each run took 2 to 5 minutes. The after runs ran three or four at a time, so their minutes are not comparable with the before runs.

## The dock

`part2_hud.gd` has six tabs:

| Tab | Tools |
| --- | --- |
| Weather | rain, clear skies (wind buttons) |
| Water | move a river, raise a spring |
| Land | shape the land, lay bare salt, ease the ground, a pass |
| Climate | early thaw, sea mist, monsoon (wind buttons) |
| Decades | wet, dry, warm, cold (wind buttons) |
| Life | plague, blight |

**Slots** (Standard Controls, `controls.gd`): `TOOL_SLOTS` is now 20 in two banks. `1` to `0` hold Part 2's first nine tools as before. `Ctrl+1` to `Ctrl+8` hold the decades, the spring, the pass, plague and blight. `Ctrl+9` and `Ctrl+0` are empty, and Part 1 leaves the second bank empty. The help (`F1`) lists the second bank in one row.

**The preview panel** (`_power_preview`):

- the plan's name and price, with a **Lasting** tag on a spring or pass;
- the summary;
- the people who gain and the people who pay (for plague and blight, "in its way", by chance);
- up to five rows: what a spring feeds before and after, a pass's ways in days, each neighbour's chance;
- the price line ("30 over empty land; 147 here, for the 261,462 people in reach").

The weather preview shows the same price line.

## The save

`kSaveVersion` is 33. A new appendix section (`Society::save_powers`) holds:

- the income last year and in all;
- the lands reached;
- the springs (cell, year, km³, record, told);
- the passes (cell, open, year, record, told, districts);
- the outbreaks (kind, origin, centre, place, years, toll, record and every case with its source, season, step, people and toll);
- the places spared and until when.

Each field is checked on load (`"corrupt powers"`). Versions 20 to 32 load with all of it empty. The old planetwide save, from before version 32, loads, and every power works on it. The legacy-layer test in `simulation_test.cpp` peels the section off to make a version-32 save. Springs and passes are applied to the world again on load (`sync_powers` in `build_society_world`). A spring rebuilds the drainage at once.

## For Living Resources and Challenges and Callings

**Living Resources:**

- Price a "let it spread" power with `scaled_cost(base, people touched)`.
- Plan it in `plan_power` style: a `PowerPlan` with effects, losers marked, and a `cells` list to draw.
- Pay for it and record it in `use_power` style: an open Intervention entry whose id the new state keeps, so the record keeps it, and a follow-up at `kFollowYears`.
- Save it in a new appendix section, as `save_powers` does.
- The tool index after `powers::kLastTool` (16) and `Ctrl+9` are free.
- Blight shows how a living thing spreads along links and to neighbours with a step limit. `seasonal_outbreaks` is the model, and its measured history (above) is the warning: in a dense world, an unlimited spread reaches everything.

**Challenges and Callings:**

- Challenges pay into the same mana. The income makes a century of a big world worth 600 to 800, so a challenge's reward should be measured against that, not against the old 5 to 40.
- `world_income()` gives the poorest tenth's food and food security. A challenge can read those as targets.
- Costs that depend on a people's beliefs (Miracles with memory) fit in `cost_scale`'s place: multiply the scaled price by a factor from the target people's beliefs.

## Checks

- **Native suite** (`build/sim_tests.exe`, run alone, on the final code): 417 of 417 test cases pass, 59 skipped (diagnostics). Along the way:
  - The legacy-layer save test failed at version 33 (`simulation_test.cpp:282`). It now peels off the powers section first.
  - "the preview tells what the weather will do" expected the flat Rain price. It now checks the base price, the people and the scaled price.
  - "Climate: three casts…" used tool 5 as its invalid index, which is now the wet decade, and the decades cost more than a start's mana. It now uses `kLastWeatherTool + 1`, gives the mana a decade needs, and checks that echoes are wetter exactly when the tool holds rain back, and never negative. That check found the negative-echo bug above.
- **New tests** in `powers_test.cpp`:
  - prices and the weather's scaled cast;
  - the income, its floor and its payment and save;
  - the first town, paid once;
  - the spring: refusals, plan, payment, the drainage flow +2 km³, food along it, wells drawn near it, save;
  - the pass: refusal on low ground; plan leaves the world unchanged; open ×0.35, closed ×3; save;
  - plague: preview, price by people at risk, deaths of 15% in four seasons (84.9% of the control's population), every case traced to an earlier one at most three steps out, end, record closed, spared, kept in a full record, save;
  - blight: refused for herders, loss for exactly six seasons, less food than the control, save;
  - a wet decade raises a dry farm's coming harvest, at the scaled price.

  All 8 pass. The spring test also checks that syncing the world twice, as a pass does, doesn't add the spring's water again. `SocietyWorld::set_springs` now adds only new springs and refuses any other change without a rebuild.
- **Smoke and flow test** (`tools/smoke-test.ps1 -NoBuild`):
  - First run: failed, because the dock check expected 9 tools. It now expects 17 in six tabs and checks that a plague armed at the homeland is previewed, priced at least at its base, and shown at the dock.
  - Second run: failed on a parse error in that new check (a lambda broken over two lines).
  - Third run: the new checks passed. "the world before the commit loads back" failed while another worktree's flow test, which shares `user://saves`, was running.
  - Final run, on the final code: passed (exit 0, 515 checks).
- **Diagnostics:** the curves and the planetwide run above.
- **A playtest** with a person has not been done. The question for it: does the player always have something worth spending on?

## Changed files

- Core:
  - `powers.h` and `.cpp` (new);
  - `society.h` and `.cpp`: the decades, `weather_cost`, milestones, the season hooks, blight in the harvest and outlook, springs and passes in the world, record keeping, the save section;
  - `society_internal.h`, `commands.h` (`Power`), `simulation.h` and `.cpp` (version 33, `plan_power`, `use_power`), `sim_runner.h` and `.cpp` (the power preview).
- Bindings: `sim_core.h` and `.cpp` (`use_power`, `power_preview`, the income, springs, passes and outbreaks, the rules).
- Game: `main.gd`, `controls.gd`, `ui/part2_hud.gd`, `ui/hud.gd`, `ui/icons.gd` (spring, pass, plague, blight), `tests/flow_test.gd`.
- Tests: `powers_test.cpp` and `mana_curve_test.cpp` (new), `simulation_test.cpp`, `society_test.cpp`, `society_loop_test.cpp`.
- Docs: this report, README, architecture, design notes, roadmap, the sprint index and the kickoffs that link here.

## Left for later

- **The outbreak preview runs low.** On the planetwide save, a plague's and a blight's single runs came out about 1.8 times the preview's expectation. The estimate (`plan_outbreak`) follows the real spread step by step, but reads today's links. Start by running the diagnostic on several places and seeds to see whether the gap is systematic. If it is, compare the links the season's spread uses (`link_map` each season) with the preview's.
- **The map doesn't draw springs, passes or outbreaks.** The state carries them (`society.springs`, `passes`, `outbreaks` with each case's direction and whether it is sick), but `society_view` doesn't draw them yet. The record and the preview's cells are the only traces.
- **Not built:** a calm or stormy sailing season, a land bridge or ford, a harbour silted or deepened, a fertile flood, and disease that arises on its own. The roadmap carries them.
- **Decades are rarely bought late.** A wet decade over a crowded region costs more than a century's income. If they should be bought more often, lower their base price, not the scale.
- **The cold decade** over a temperate valley changed nobody's food on the planetwide save. It matters only near a crop's warm limit, and its tooltip says so. A playtest should check whether players find a use for it.
