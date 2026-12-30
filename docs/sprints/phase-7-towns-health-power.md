# Technology web Phase 7: towns, health and power

Branch `town-health-power`, from main at 41a94e96 (PR #157). Phases 1 to 6 are merged.
The plan, scenarios and risks below were written before implementation and tuning.

## Plan

Five increments, each validated before the next.

1. **The growing town.** A place has water, filth, hands and buildings, and its growth depends on them.
2. **Water and sanitation.** Whether there is enough water and whether it is clean are separate facts.
   Wells, guarded springs and drains are dug by hands, sized for the people of the day, and need upkeep.
3. **Contagion and public health.** Two human sicknesses: a flux that rises from fouled water and a fever that
   travels with people. Care and keeping the sick apart are learned from need, and each costs something.
4. **Mechanical power.** Lifting wheels, water mills, windmills, draught furnaces and pumps. Each needs its
   site, its upkeep and, for furnaces, fuel.
5. **One history that connects them**, and a society that lives well another way.

## Scenarios, written before implementation

| # | Scenario |
| --- | --- |
| 1 | **Water short is not water foul.** A great village on dry ground has clean water and too little of it. A great village on a slow river has plenty and it is foul. |
| 2 | **Different answers.** The dry village gains from wells and not from drains; the foul one from guarded springs and drains and not from wells. |
| 3 | **Works are outgrown.** Wells dug for a village no longer serve it once it has doubled, until more are dug. |
| 4 | **Upkeep.** Works with no timber to mend them decay and serve less; with timber again they recover. |
| 5 | **A small place thrives without any of it.** A small fishing or herding village by clean water keeps none of these and suffers nothing for it. |
| 6 | **Contact carries the fever.** A fever in one village reaches the villages linked to it, and never one with no link. The Record says where it came from. |
| 7 | **Survivors are spared for a while.** A village struck once is harder to strike again, less so a generation later. |
| 8 | **Shut gates.** A village that keeps the sick apart catches less, and its trade links stop while its gates are shut, with the food that came by them. |
| 9 | **Care.** A village that tends its sick loses fewer of them, and grows a little less food. |
| 10 | **Clean water prevents the flux.** Over many years a village with drains and guarded springs loses fewer to it. |
| 11 | **A mill wants a stream.** A water mill works on a flowing river and not on dry flat ground; a windmill works on open windy ground. Where neither, nothing turns. |
| 12 | **Power frees hands.** A farming village with a working mill has more people in crafts than the same village without, and eats no worse. |
| 13 | **A furnace eats wood.** A working furnace takes timber; without fuel it goes out and gives nothing, and relights when fuel returns. |
| 14 | **A pump works a deep mine.** Past the easy ore, a village with working pumps gets more from a deep vein than the same village without. |
| 15 | **Nothing from nothing.** A practice known and not used, or used on the wrong ground, changes no food, people or goods. |
| 16 | Same seed, same history; a saved and reloaded world continues bit for bit; watched and unwatched worlds still develop alike; a save from Phase 6 loads. |
| 17 | **A connected history** (planet): in a fixed-seed world, a town grows, sickens, answers and changes, and each step can be named from the Record and its page. |

## Regression risks

- Deaths from sickness and fouled water collapse populations or make every great village shrink.
- Ten more practices crowd out old crafts (as Phase 6's first version halved weaving).
- Mills or furnaces raise population or food without cost.
- Sickness follows the camera, or depends on the order of villages.
- Shut gates starve villages in a loop.
- Older saves failing to load (save version 69), or slower simulation and larger saves.

Tuning stops after three rounds per goal.

## As built

Save version 69. Version 68 saves load. Ten practices join the web, and the rules live in
[`civic.h`](../../sim/core/include/societas/sim/civic.h) and `civic.cpp`.

| What | How it works |
| --- | --- |
| Water | Two separate readings: enough, from the river, lake, springs and rain at hand, and clean, from how many people share it. |
| Wells, guarded springs, drains | Dug for a number of people, take hands and timber, and decay without them. |
| Flux and spotted fever | The flux rises from foul water, the fever from crowding. Both travel along open trade links and are kept in the save with where they rose. The fever leaves some immunity. |
| Tending the sick, shut gates | Tending saves lives and takes hands. Shut gates keep sickness out and stop the trade that came by the road. |
| Lifting wheels, water mills, windmills | Want a river or wind and upkeep. A working mill frees farming hands. A wheel waters more fields and softens a low river. |
| Kilns and furnaces, pumps | A furnace burns wood or coal and goes cold without it. A pump wins back part of a deep vein. |

The village's **Details** tab says what its water, sickness and power are doing, and why a mill stands
idle. A water mill stands in the shallows and a windmill past the end of a street.

No step unlocks a town. A village grows or not from food, water, hands and sickness as before.

### A history from a real world

Seed 7, year 1000:

- **Thukol's Hearth**, 24,000 people on a great river. Its water is foul although its drains serve about
  30,000. The flux reached it this year from Swastok, and it remembers a spotted fever from Yahokesh seven
  years earlier. Its gates are shut, a water mill turns and its kilns are lit.
- **Ayos**, 36,000 people, takes its power from a windmill instead.
- Most villages there have neither mill: 34% use a water mill and 7% a windmill.

These are readings of one year. The sprint did not follow one village through the whole chain year by year.

## Measured

Six fixed seeds to year 1500, against the unchanged Phase 6 build (41a94e96), no player.

| Seed | People, millions (before, after) | Crafts and trade, % of people | Villages with a water mill / windmill in use |
| --- | --- | --- | --- |
| 7 | 18.8, 21.2 | 18.8, 21.6 | 38% / 6% |
| 9 | 18.1, 18.1 | 23.5, 24.6 | 27% / 15% |
| 22 | 19.9, 20.0 | 17.5, 21.4 | 49% / 8% |
| 1 | 14.6, 15.1 | 17.8, 21.0 | 15% / 27% |
| 3 | 36.7, 32.8 | 19.1, 21.6 | 23% / 16% |
| 13 | 26.5, 24.8 | 18.0, 17.3 | 28% / 8% |

- **People:** 2% fewer in total at year 1500, from 11% fewer (seed 3) to 13% more (seed 7).
- **Old practices:** villages using them fell 2% in total, in line with the people. The number of kinds in use
  is the same in four seeds, one higher or lower in two.
- **Sickness:** over 1,500 years, 4.5 to 7.5 million die of spotted fever in a world, 0.1 to 0.25 million of
  the flux and 1.2 to 1.8 million of foul water.
- **Speed and memory:** seeds 9 and 22 to year 1000 take 46 to 51 s on both builds and peak near 1 GB.
  Save size at year 1500 moved between 14% smaller and 22% larger.

## Checks

On Windows, December 30, 2026.

- Full native suite and the bounds-checked suite (311 tests) pass. Technology web checks and document links pass.
- Godot smoke, opening, audio and flow stages pass.
- Timing: the native suite takes 184 s, audio 83 s and flow 278 s, all over their usual times. Unchanged main takes
  181 s, 83 s and 281 s on the same machine, so this phase does not cause it. The bounds-checked suite took 79 s
  against a usual 55 s and was not timed on main.
- A Phase 6 save loads.
- Two older tests changed. `technology_web_test.cpp` lists the ten new ids, and its made-up use values now stay
  under the loader's limit. `rain_stops_test.cpp` gives the downwind village wells, since 20,000 people on 360 mm
  of rain cannot water themselves without them, and one hunger comparison is now "no worse" because neither
  history leaves them hungry.

## Limits

- **Water shortage hardly happens in real histories.** Villages settle where water is plentiful and stay small
  elsewhere, so under 1% are ever short, and wells were found in only one of six seeds. The scenario tests
  show the rule. The three tuning rounds for water are used up: the first made shortage common and broke
  older histories, the second removed it, the third kept older histories and did not bring it back.
- **Unwatched land differs.** Far from the camera, sickness kills about as many per person, but in smaller and
  more numerous outbreaks, and furnaces and shut gates are much rarer. Unwatched land already grew several
  times faster before this phase (25.0 against 7.2 million at year 1000 in seed 7), which is unchanged.
- Lifting wheels and pumps are rare.
- Wells, drains, furnaces and sickness have no new picture. Mills do not turn, and an idle mill looks like a
  working one.
- No person has play-tested the pacing.

## Playtest

`societas-playtest-saves\phase-7\phase7-seed7-year1000.societas`, beside the Phase 6 saves.

1. Find Vedost (water mill) and Ayos (windmill), and open each one's **Details**.
2. Open Thukol's Hearth. Read where its sicknesses began, then watch whether its gates open again.
3. Judge whether sickness is too deadly, too quiet or about right, and whether the Details section is worth
   its room.

## Phase 8 handoff

- Decide first whether water shortage should matter. It needs villages to outgrow their water, which means
  settlement choosing sites by something other than water, or drought that lasts.
- Mills, furnaces, fuel and pumps are the base industry can build on. `civic::Place` holds them per village.
- Close the gap between watched and unwatched land before long supply chains depend on it.
- The web holds up to 255 entries; 43 are used.
