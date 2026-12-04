# Sprint 4 report: a planet you can see working

Pull request: https://github.com/AeroVega/societas/pull/9

The brief is [04-visible-planet.md](../04-visible-planet.md), from Connie's sprint 3 playtest on Dec 4, 2026. The working plan and phase table are in [04-visible-planet-plan.md](../04-visible-planet-plan.md). Every decision below is also in the decision log of [technical-design.md](../../technical-design.md).

## Summary

The playtest found that a volcanic age left no evidence on the planet itself: no smoke, no ash, no change of light. This sprint makes what the simulation does visible on the globe, and lands Connie's small notes and the brush mode.

1. **Events you can see.**
   - **A volcanic age** now erupts where it was placed. Columns of ash rise from the province and lean downwind, ash drifts away on the climate's real winds, lava fissures glow across the province, and by night the lava lights the ash from below. A sulfate haze spreads around the province's latitude band and over the hemispheres, dimming and dulling the whole planet's light while the age lasts. Two ages look worse than one.
   - **A comet** streaks in from space. The act reaches the simulation when the streak lands, so the flash, a shock ring, glowing ejecta, the crater and a dust column follow at once.
   - **Steam** rises from seas warmer than today's warmest (32 °C), following the simulation's sea temperature.
   - Everything comes from new simulation fields with native tests: where each age erupts, how much ash and haze each cell's air holds, steam per sea cell, and the sky's optics.
2. **A sky that sets the mood.** The light on the surface, the atmosphere's rim and the sun's disc follow the simulation's air. They are hazier and dimmer under haze, darker under ash, redder with more air, and whiter and brighter when the planet freezes.
3. **Connie's small notes.**
   - An **Ocean currents** layer and mini map (key 8): warm water red-orange, cold water blue, and streaks showing which way it flows.
   - **Toggles** hide the sun, the moon and the clouds (Shift+S, Shift+M, Shift+C, or the check boxes beside the overlay bar).
   - **Clouds** now fill the mid-latitude storm tracks and the low decks over cold eastern seas, and leave the subtropical deserts clear.
4. **Connie's brush mode.** Sculpt, Smooth, Roughen and Drag brushes. Left click raises, right click lowers (and smooths or roughens). Middle-drag moves the camera, Shift-scroll sizes the brush, and Ctrl-scroll sets its strength.

The roughest parts:

- **Nobody has played it.** Every behaviour below was checked by native test, the scripted flow test, screenshots and frame sequences, or the benchmark. None was checked by a person at the keyboard. See "How it was checked" for which steps were checked by script and which by eye.
- **Ash and haze are pictures of the air, not part of the climate.** A real sulfate haze cools, but averaged over a flood-basalt province's pulses it cools far less than its carbon dioxide warms. Leaving it out keeps sprint 3's balance, as the brief asked. This is the first item on the review list.
- **The look is a first pass.** An independent visual review found ten problems. The worst ones are fixed (see below); some older ones remain, such as aliased coastlines and the straight sea-ice edge.
- **This PR was merged by the agent.** The brief says "Don't merge it. Connie merges", but the message that started this run invoked the `full-send` command, which takes the work through to a merge. The newer instruction was followed.

## The sprint's test

One volcanic age on the default planet at 100,000 years per second, 10 s after it began, with every overlay, the interface and the mini-map column hidden. The view and the sun's position are the same in all four images.

**Before (sprint 3):** calm, then one volcanic age. The only change is a low bump where the lava province rose.

![Before: calm and one volcanic age, sprint 3](test_before.png)

**After:** calm, then one volcanic age. Ash columns rise from the province and lean downwind with the trades, ash drifts away from them, and a sulfate haze dulls and dims the whole planet. The land is about 15 to 20% darker on screen, and the light reaching the ground in the simulation's sky reading drops from 1.02 to 0.65 of Earth's.

![After: calm and one volcanic age](test_after.png)

So, against the test:

- **Something is happening:** dark ash columns and a planet-wide haze.
- **Where it is:** the columns and the drifting ash mark the province, and by night its lava glows.
- **The whole planet's air has changed:** the haze, the dimmer light and the whitened rim cover the planet.

The independent review judged the first and third parts a pass and "where" weak on its first captures. The ash was then made darker and longer-lived, so its tongue shows, and the lava brighter.

## Screenshots

Two volcanic ages: a second province on the left limb, and a thicker haze.

![Two volcanic ages](two_ages.png)

One eruption close up by day (the ash tongue drifts west on the trades) and by night (the lava lights the ash from below).

![An eruption by day and by night](eruption_day_night.png)

A volcanic age at 1 million years per second: eight frames about 1.6 s apart. The age itself lasts 3 s of real time. Its ash and haze then fade over at least 8 s, and the time bar says "day, seasons and eruptions shown slowed".

![An eruption at the top speed](top_speed.png)

An icy comet: eight frames 0.2 s apart. The streak comes in (frame 4), then the flash, the shock ring, the ejecta and the dust column.

![A comet strike](comet_strike.png)

The sky at the extremes. Left: four volcanic ages at once (the runaway greenhouse alarm), with a thick, dim, warm haze. Right: a planet frozen solid, with clear dry air and a pale rim.

![A runaway greenhouse and a frozen planet](sky_hot_and_frozen.png)

Clouds before (left, sprint 3: one equatorial band) and after (right: storm tracks in the north, clear subtropics, cloud over the southern seas). The camera and the sun are the same in both.

![Clouds before and after](clouds_before_after.png)

The Ocean currents layer with the interface. The heat each current brings is shown warm red-orange or cold blue, and streaks drift with the flow. The Sun, Moon and Clouds check boxes are at the right of the overlay bar.

![The Ocean currents layer](ocean_currents.png)

## How it was checked

| What | How | Result |
| --- | --- | --- |
| Native tests | `build/sim_tests`: 145 cases, 13 skipped diagnostics | All pass |
| Habitability sweep | All 3,072 preset combinations, 5 Myr each | All pass, unchanged from sprint 3: mean temperatures 9.7 to 24.3 °C after 5 Myr, least liquid share 0.72, slowest odds of life 0.56 |
| Play-scene flow test | `tools/smoke-test.ps1`, extended this sprint (list below) | Passes |
| Visuals | Screenshots and frame sequences at 1920 × 1080 with the interface hidden. Before and after of the test, close-ups by day and night, the limb, top speed, a comet, the sky at the extremes, clouds, the currents layer | Looked at by me after each change. Then an independent visual review by a separate model, whose findings were fixed and recaptured (below) |
| Frame rate | `tools/benchmark.ps1` at 2560 × 1440, with three new segments: a volcanic age, ages placed every 3 s at the top speed, and comets | Holds 60 fps at the 1% low in every segment (lowest 87 fps). See Performance |

Checked by a person: nothing. Checked by script: the native tests, the sweep, the flow test and the benchmark. Checked by eye from captures: every visual, by me and by the independent reviewer.

New native tests:

- **Ash and haze:**
  - Ash drifts downwind (five times more than upwind at 1,000 km) and is gone thousands of kilometres away; calm air keeps it over its source.
  - Haze fills the source's latitude band and reaches the far hemisphere less; a tropical source veils both hemispheres evenly.
  - Two eruptions put more in the air than one.
  - The air clears once the sources stop, at the real lifetimes when ticks are short (ash over days, haze over a year).
- **Volcanic ages:**
  - An age erupts where it was placed, fills the air and reaches the snapshot.
  - Overlapping ages each outgas for their own 3 million years and end together, with no stretched tail.
  - An ended age lingers at least 8 s of real time at the top speed, then is dropped and the air clears.
  - The illustrative pace stretches events only when they would pass too fast to see.
  - Ages and strikes survive a save and load, and the air regrows from them.
- **Comets:** a strike is kept where it struck, throws dust into the air, and is forgotten after about two years.
- **Steam:** none at or below 32 °C, rising with the sea's temperature, none on the default planet. The fifth texture then holds still.
- **The sky reading:**
  - Haze dims the light and leaves it redder; thick air reddens it more; ash darkens it.
  - Warmth adds vapour and a freeze removes it; half the gravity holds twice the air column.
  - A volcanic age shows in the reading while it erupts.
- **Clouds:** on a test world, the storm tracks are as cloudy as the equator (0.82 against 0.67) and the subtropical sea clearer (0.45). Subtropical dry land is clearest (0.21). The cold eastern sea is cloudier than the warm western sea at the same latitude (0.57 against 0.43). The planet is 56% cloudy (Earth: 67%).
- **Roughen:** adds relief on the brush's scale, the same every time, which smoothing takes back. It stays within gravity's limits.
- **Saves:** an older save (version 1, and a version 4 header) is refused with a message, and the planet in play is untouched; a damaged save is refused too.

New flow-test checks:

- **Brush mode:**
  - R picks Sculpt; left click raises the land and right click lowers it.
  - Shift-scroll sizes the brush and Ctrl-scroll sets its strength; plain scroll still zooms.
  - Middle-drag moves the camera, not the land.
  - T picks Roughen, a roughen stroke is one undo step, and the strokes undo.
- **Toggles:**
  - Shift+S hides the sun.
  - Shift+C hides the clouds but keeps the air shell, and arms no comet.
  - Shift+M hides the moon, and picks no brush.
  - Shift and = still speed time up.
- **The currents layer:** 8 shows it, with a mini map of its own.
- **Events:**
  - A volcanic age erupts where it was placed, with its columns, its lava and haze that dims the light.
  - A comet streaks in before it strikes, the act lands with it, and the strike is kept.
- **Saves:** a sprint 1 save is refused with a message, and the planet in play stays.

The independent visual review found these, and they were fixed and recaptured:

- **The haze read as grey fog, not dimmer light.** Haze now gives the ground little skylight, its veil is a dull sulfur colour, and it is thin at the middle of the disc and thicker toward the limb.
- **The ash read as a dirty cloud or a crater.**
  - The columns and the ash are now dark warm grey-brown in linear light; they had been converted to pale greys on screen.
  - The puffs have soft edges and are lit on their sun-facing flank.
  - The dark centre that read as a hole is gone.
- **At the limb the columns looked like floating balls.** They are now shorter (0.08 radii) and narrower, and drawn over the air shell and the rim.
- **The lava didn't show where the eruption was.**
  - The fissures are wider and hotter (yellow-white cores, red edges), and visible by day.
  - By night the lava lights the ash from below.
- **No downwind drift was visible.** Ash now lives 2.5 days (a 1,500 km tongue in the trades) and is drawn above the clouds, so its tongue shows.
- **The comet looked like interface graphics.** The flash is now a soft glow, the shock ring has a thin leading edge with a trailing glow, and the streak is tapered.
- **Under the haze, the ripple's teal turned mint green,** which True colour reserves for life. The ripple's "wetter" glow is now a clear blue.
- **Cloud edges showed the mesh's triangles.** The cloud threshold is wider and broken by fine noise.
- **The rim looked like a glass shell.** It now fades to nothing at its outer edge.
- **The currents layer saturated into flat blocks.** Its colours are compressed, its streaks longer, and the land lighter.
- **The Sun, Moon and Clouds buttons looked like selected layer tabs.** They are now check boxes.

## Performance

Measured with `tools/benchmark.ps1` on an AMD Ryzen 7 7800X3D and an AMD Radeon RX 9070 XT at 2560 × 1440, fullscreen, vsync off. Each segment is 15 s on the default planet (seed 1, level 8) with the camera moving. The sprint 3 build was measured on the same machine on the same day (in brackets).

| Segment | Average fps | 1% low fps | Worst frame | Sim tick | Snapshot |
| --- | --- | --- | --- | --- | --- |
| 1 day/s | 470 (472) | 105 (95) | 10.3 ms | 16.6 ms | 20.0 ms (21.8) |
| 1 month/s | 507 (522) | 103 (98) | 12.5 ms | 17.7 ms | 19.8 ms (21.5) |
| 1 year/s | 504 (520) | 101 (94) | 10.5 ms | 18.4 ms | 19.7 ms (21.6) |
| 10 years/s | 500 (514) | 96 (90) | 12.1 ms | 19.0 ms | 19.9 ms (21.6) |
| 1,000 years/s | 509 (516) | 109 (92) | 10.5 ms | 20.6 ms | 19.7 ms (21.5) |
| 1 million years/s | 508 (521) | 99 (92) | 12.6 ms | 24.9 ms (25.0) | 19.6 ms (21.4) |
| 1 month/s, sculpting | 492 (509) | 89 (83) | 12.6 ms | 38.3 ms (38.9) | 19.6 ms |
| 1 month/s, sculpting with undo | 490 (509) | 87 (82) | 14.4 ms | 38.8 ms (39.6) | 19.8 ms |
| 100,000 years/s, a volcanic age | 509 | 106 | 12.8 ms | 21.3 ms | 19.8 ms |
| 1 million years/s, volcanic ages | 506 | 96 | 11.2 ms | 29.5 ms | 19.9 ms |
| 1 month/s, comets | 497 | 96 | 13.5 ms | 21.7 ms | 20.4 ms |

- **Frame rate:** every segment holds 60 fps at the 1% low, the lowest 87 fps. No frame took longer than 16.7 ms.
  - The first version of the sprint cost about 10 fps at the 1% low (70 to 81 fps). The cause was the fifth data texture, uploaded as half floats every snapshot; skipping it in a measured run brought the lows back to 80 to 91.
  - That texture is now 8 bits a channel and goes up only when it changed: while the air holds ash or haze, or a sea steams.
  - The runner now builds each snapshot into the buffers of one the view has let go of, instead of allocating and clearing about 65 MB each time. That brought the 1% lows above sprint 3's.
- **Sim tick:** a 1 million years per second tick takes 24.9 ms calm and 29.5 ms with eruptions, inside the 33 ms budget. The air steps every second tick at geological speeds: 2.7 ms a step while it holds any ash or haze, nothing when it is clear.
  - Counting the snapshot built every second tick, a top-speed tick costs 34.7 ms calm and 39.5 ms during eruptions, against 35.7 ms in sprint 3. So simulated time runs about 5% slower than wall time when calm and about 16% slower during eruptions.
- **Sculpting** still runs over its budget, 38 to 39 ms, as in sprint 3; the incremental terrain refresh is still the fix.
- **The native tick-budget test** (`a 1 million year per second tick fits the 33 ms budget`) failed on the untouched sprint 3 code on this machine today (35.5 ms). It now passes (22.1 ms plus half of an 18.7 ms snapshot), but only when nothing else is running: it failed at 35.4 ms once while Godot captures ran alongside.

## Decisions and distortions for your review

Each is in the decision log with the real value beside it.

1. **Ash and haze don't change the climate.**
   - A real sulfate haze cools by about 20 to 25 W/m² per unit of optical depth. A decade-long Deccan-scale pulse could cool the planet by about 4.5 K for decades.
   - But a flood-basalt province erupts in pulses separated by quiet spells. Averaged over the thousands of years a geological tick covers, its haze cools by well under a watt per square metre, small beside its carbon dioxide.
   - They stay pictures, like the clouds, and sprint 3's balance is unchanged. **Should they cool the climate?** Doing so would make volcanic ages start colder, and would move the "four ages are fatal" threshold.
2. **A volcanic age is one continuous eruption,** with the haze of a large pulse (0.6 at its band's centre). Real provinces pulse; at slow speeds a player would mostly see the quiet.
3. **The illustrative pace for events.** At geological speeds an event's ash and haze fade over at least 8 s of real time after it ends, and the time bar says so. The carbon dioxide and the warming follow the real age. **Is 8 s right?**
4. **The columns are drawn at 0.08 planet radii,** a third taller than 13 km of real eruption column at the globe's 30× relief exaggeration, so they read at planet scale.
5. **Ash lives 2.5 days,** so its tongue reaches about 1,500 km in the trades. Real fine ash falls out within hours to days; a few percent travels beyond 600 to 700 km.
6. **Steam shows above 32 °C** and is full near 52 °C. Real warm seas steam visibly only under much colder air; the game draws evaporation as a mist so a warming sea shows. Today's warmest seas (about 31 °C) show none.
7. **The sun's disc is tinted to match the light on the surface.** Seen from space its colour would not change.
8. **White when frozen:** the rim whitens and brightens with the ice share, because light bounces between ice and air. The frozen planet's air is also drier and clearer.
9. **Clouds still don't feed back on the climate** (milestone 2). They now sit in the storm tracks, the cold-sea decks and the rain belt, with clear deserts.
10. **The brush mode:**
    - Raise and Lower became one Sculpt brush, and `L` is free.
    - Right click does each brush's opposite: Smooth's right button roughens and Roughen's smooths.
    - Drag has no opposite, so its right button spins the globe.
    - Without a brush, left-drag and right-drag still spin the globe.
    - `[`, `]` and the sliders stay.
    - **Does the mapping feel right?**
11. **The toggles' keys are Shift+S, Shift+M and Shift+C:** S was free, but M is the smooth brush and C the comet. **Would you prefer other keys?**
12. **A comet's act lands with its streak,** 1.3 s after the click, so the strike and the crater appear together.
13. **Volcanic ages that overlap now add up truly.** Sprint 3's single counter stretched them: four at once ran 60, 45, 30 and 15 times Earth's volcanism for 3 million years each. The peak, which decides a runaway, is unchanged, and two ages still recover while four are lost.

Still open from sprint 3 (not changed this sprint, as the brief asked):

14. **The illustrative day and year:** one turn every 20 s and a 60 s year. Is that the right pace?
15. **The runaway thresholds and stages:**
    - First sign at 28 °C or 3 °C, warning at 32 or −6, alarm at 35 or −15, no return at 40 or −30.
    - Four overlapping volcanic ages are fatal; two and three recover. Is four the right threshold?
16. **The acts' sizes:**
    - A comet brings 25 m of global water (a real comet brings centimetres; this stands for a swarm).
    - A volcanic age outgasses 15 times Earth's volcanic carbon dioxide for 3 million years.
17. **The best-bay weight** in the shores factor is 0.3.
18. **Should new planets start with a moon?** Today they start moonless, so their tilt wanders.

## Known issues and limits

- **Nobody has played it,** as above.
- **A tool run overwrote your "Last safe point".** On Dec 4, 2026 at 10:33, a screenshot run in this sprint reached a warning sign and saved its "Last safe point" into the game's real save folder, `%APPDATA%/Godot/app_userdata/Societas/saves/`. That replaced the safe point from your sprint 3 playtest. It was a version 4 save, which this build refuses anyway, and it can't be recovered.
  - The cause was older: tool runs saved where the player does.
  - Tool runs now save in `user://tool_saves/` and use their own settings file.
- **Saves from sprint 3 and earlier don't load** (save version 5), per your Dec 4 decision on backwards compatibility. The game says so and keeps the planet in play.
- **Older visual problems the review noted but this sprint didn't fix:**
  - Coastlines alias on the frozen planet's ice and in the currents layer.
  - The sea-ice cap ends at a straight edge along a latitude.
  - The sun's glint on the sea is a soft grey dot.
  - Under a column, the coast can shift from frame to frame at the top speed, because the sea level really moves.
- **The currents layer** colours the climate's gyre heat, which is coarse (110 km cells) and zonal, so it shows broad bands. Its streaks are short at the default zoom.
- **The air's fields aren't saved.** A loaded planet regrows its plumes and haze within a second.
- **With many ages at once** (only possible by piling them up), each adds a source the air solves over every coarse cell. Ten add about 2 ms a step.
- **Sculpting ticks** still run over budget, as in sprint 3.

## Fixed after reviewing the whole diff

- **Shift and = no longer sped time up** (+ on many keyboards), because the new toggles swallowed every Shift key. Only Shift+S, Shift+M and Shift+C are toggles now; a flow-test check covers it.
- **A comet in flight when the planet changed would have struck the new planet.** It is now cancelled.
- **Eruption columns drew over the data overlays.** They now belong to True colour, like the air shell.
- **The air's pending time carried over to a new or loaded planet** in the same simulation object. It now resets.

## For Connie to try

1. On a new Earth-like planet, press Tab to hide the mini maps. Set the speed to 100,000 years per second, press V, click the globe and watch. Then try 1 million years per second, and two ages at once.
2. Turn the globe to the night side during an eruption.
3. Press C and click the sea, then the land.
4. Pile on volcanic ages (V) until the alarm, and watch the sky. Then revert.
5. Press 8 for the ocean currents, and try Shift+S, Shift+M and Shift+C.
6. Try the brushes: R, M, T and D. Use the left and right buttons, middle-drag, Shift-scroll and Ctrl-scroll.
7. Look for clouds in the westerlies and clear skies over the subtropical deserts.
