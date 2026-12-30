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
| Water | Two separate readings: enough, from the river, lake, springs and rain at hand, and clean, from how many people share it. Heat takes back rain, and land a town spreads into adds a fifth of its own water, since it must be carried in. |
| Wells, guarded springs, drains | Dug for a number of people, take hands and timber, and decay without them. |
| Flux and spotted fever | The flux rises from foul water, the fever from crowding. Both travel along open trade links and are kept in the save with where they rose. The fever leaves some immunity. |
| Tending the sick, shut gates | Tending saves lives and takes hands. Shut gates keep sickness out and stop the trade that came by the road. |
| Lifting wheels, water mills, windmills | Want a river or wind and upkeep. A working mill frees farming hands. A wheel waters more fields and softens a low river. |
| Kilns and furnaces, pumps | A furnace burns wood or coal and goes cold without it. A pump wins back part of a deep vein. |

The village's **Details** tab says what its water, sickness and power are doing, and why a mill stands
idle. The streets show it too, with models built in Blender
([`civic_works.py`](../../game/assets/art/src/civic_works.py)):

| Seen | When |
| --- | --- |
| A water mill in the shallows, a windmill past the end of a street | The practice is in use. The wheel or sails turn only while the mill is working, and stop while time is stopped or with reduced motion. |
| A lifting wheel in the river, or a well sweep by other water | Water lifting is in use. |
| A pump at a street end | Pumps are in use. Lifting wheels and pumps turn while they work. |
| Dug wells on the verges, up to six | Wells are in use; more as more are dug. |
| Stone drains along the main streets, a roofed spring house | Drains or guarded springs are in use and in repair. |
| Kilns and a tall furnace past the street ends | Furnaces are in use. A lit one glows and smokes. |
| Red cloths on poles by homes, and an awning apart where the sick are tended | Sickness this year; more cloths the worse it is. |
| Bars across the roads out | The gates are shut. |

The counting, credit and rule practices of Phase 6, which had nothing to see, now have a piece near the square
or the edge of town: a tally post, calendar stones, a frame of knotted cords, a scribes' house, scales, a shell
stall, a mint, a lending house, a memory keepers' circle, a school, a law stone and star stones by the shore.

A piece that would stand in water or on too steep a slope is left out, as other
scenery is, so a particular village can lack one.

No step unlocks a town. A village grows or not from food, water, hands and sickness as before.

### A history from a real world

Seed 7, year 1500:

- **Rosturad**, 88,000 people, turns a water mill. Its water is plentiful and somewhat foul.
- **Ayos**, 35,000 people, takes its power from a windmill instead.
- **Restand**, 24,000 people on dry ground, is short of water.
- **Thoda's Rest**, 22,000 people, dug wells and is short no more.
- **Sterkok**, 48,000 people, has sickness in its streets.
- Most villages there have neither mill in use: 38% use a water mill and 6% a windmill.

These are readings of one year. The sprint did not follow one village through the whole chain year by year.

### Water, corrected after review

The first version found wells in one seed of six. Two faults hid shortage: each neighbouring area a town
spread into added 60% of the **home** cell's water, so large towns never ran short, and springs on dry ground
watered 4,000 people however hot it was. Springs now water 800, rain loses 10 mm for each degree above
freezing, and a spread town gains a fifth of each neighbouring area's own water. This is one change beyond the
three tuning rounds, made at the reviewer's request.

## Measured

Six fixed seeds to year 1500, against the unchanged Phase 6 build (41a94e96), no player.

| Seed | People, millions (before, after) | Crafts and trade, % of people | Villages with a water mill / windmill in use |
| --- | --- | --- | --- |
| 7 | 18.8, 20.6 | 18.8, 21.9 | 38% / 6% |
| 9 | 18.1, 18.4 | 23.5, 24.2 | 30% / 16% |
| 22 | 19.9, 19.2 | 17.5, 22.2 | 49% / 8% |
| 1 | 14.6, 14.8 | 17.8, 20.3 | 16% / 27% |
| 3 | 36.7, 32.8 | 19.1, 20.9 | 20% / 15% |
| 13 | 26.5, 24.6 | 18.0, 17.4 | 28% / 8% |

- **People:** 3% fewer in total at year 1500, from 11% fewer (seed 3) to 10% more (seed 7).
- **Old practices:** as many villages use them in total as before. The number of kinds in use is the same in
  four seeds and one lower in two.
- **Water:** 0.2 to 3.3% of villages are short in the year read, and 1.9 to 6.1% have foul water.
- **Sickness:** over 1,500 years, 4.5 to 7.3 million die of spotted fever in a world, 0.1 to 0.23 million of
  the flux and 1.2 to 1.8 million of foul water.
- **Speed and memory:** seeds 9 and 22 to year 1000, two runs each, take 47 to 52 s against 50 s before and
  peak near 1 GB. Save size at year 1500 moved between 12% smaller and 24% larger.

## Checks

On Windows, December 30, 2026.

- Full native suite and the bounds-checked suite (311 tests) pass. Technology web checks and document links pass.
- Godot smoke, opening, audio and flow stages pass.
- Timing: audio takes 83 s and flow 280 s, over their usual times; unchanged main took 83 s and 281 s on the
  same machine. The opening stage takes 56 to 57 s against a usual 45 s, alone and with or without the new
  shader code; it was not timed on main. The bounds-checked suite takes 79 s against a usual 55 s and was not
  timed on main.
- In-game captures on a year 1500 save show each new piece, and two captures at different moments show the
  sails, the wheel and the smoke moving.
- A Phase 6 save loads.
- Two older tests changed. `technology_web_test.cpp` lists the ten new ids, and its made-up use values now stay
  under the loader's limit. `rain_stops_test.cpp` gives the downwind village wells, since 20,000 people on 360 mm
  of rain cannot water themselves without them, and one hunger comparison is now "no worse" because neither
  history leaves them hungry.

## Limits

- **Water shortage is a dry country's trouble.** After review, the water rule was corrected (below). Villages
  between 250 and 500 mm of rain with no river or lake now dig wells: at year 1500, 18 of the 44 that know
  wells use them in seed 7, and 231 of 392 in seed 3. Across a whole world 0.5 to 2.5% of villages are short
  in a given year. Most dry villages stay too small to outgrow their water.
- **Unwatched land differs.** Measured before the water correction and not repeated: far from the camera, sickness kills about as many per person, but in smaller and
  more numerous outbreaks, and furnaces and shut gates are much rarer. Unwatched land already grew several
  times faster before this phase (25.0 against 7.2 million at year 1000 in seed 7), which is unchanged.
- Lifting wheels and pumps are rare.
- The pieces do not yet keep clear of every other piece of scenery, so two can touch.
- Nobody is drawn working at a well, a kiln or a school.
- No person has play-tested the pacing.

## Playtest

`societas-playtest-saves\phase-7\phase7-seed7-year1500.societas`, beside the Phase 6 saves.

1. Find Rosturad (water mill) and Ayos (windmill), watch them turn with time running, and open each one's
   **Details**.
2. Visit Thoda's Rest (wells), Restand (short of water) and Sterkok (sickness), and compare the streets with
   what **Details** says.
3. Judge whether sickness is too deadly, too quiet or about right, and whether the Details section is worth
   its room.

## Phase 8 handoff

- Decide whether water shortage should matter outside dry country. That needs settlement to choose sites by
  something other than water, or drought that lasts.
- Mills, furnaces, fuel and pumps are the base industry can build on. `civic::Place` holds them per village.
- Close the gap between watched and unwatched land before long supply chains depend on it.
- The web holds up to 255 entries; 43 are used.
