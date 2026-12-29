# First-player readiness · December 28–29, 2026

For Connie. Keep this report separate from the [blank observation sheet](first-player-observation.md).

Started at `afd4d5a2a47f7da1b1e6c0fb9e907368445a068b` after confirming #139, #140 and #141 merged to main. Windows 11, Radeon RX 9070 XT, Godot 4.8, High, maximized on a 2560 × 1440 display. Mailbox VSync fell back to Enabled. The play observations are from automated interaction with the standalone window, using the visible interface and ordinary input. Only tomorrow's player can tell us whether it is fun.

## What changed

- **Launch.** A new profile stayed on the completed emblem for over a minute and Windows stopped receiving responses. Explain the first-run wait before loading graphics. This does not shorten shader compilation.
- **Decisions.** Plant forest and follow the watch. The original annual output was described as current for eight seasons. A new salt source promised success at one unit when it takes more than one. Label the starting output and use the actual growth threshold. Show the two calendar dates without a rounded interval that read as one year from year 2 to year 4. Previously saved goal text stays as written.
- **Weather.** Cast near neighbouring settlements and follow a season. Two rows said “The river valley of Veitakim” with different numbers. Show the current community name with the original location. Remove the misleading minus on zero losses.
- **Help a people.** The illustration showed static on first open and after the panel changed height. Request another draw when its surface resizes.
- **Export.** The standard export still fails preparing optional Aru stories at “The handoff is missing”. The fixed seed no longer follows the scripted family split. The separate `tools/export-playtest.ps1 -NewGameOnly` path exports a new-game session without story fixtures. It keeps saves and settings separate. Keep the folder together. Checked object files no longer invalidate an otherwise current extension.

## Play notes

The isolated export is from `d9519e43d69ff2bfa3daa8fde5db88dd7ded165e`. Double-click `build/new-game/Societas.exe`. The pack and simulation DLL in the verification copy matched by SHA-256. Its separate profile leaves the first launch for the tester.

Default seed 1. Inspected Options and Controls, watched formation, paused, zoomed over a bay, raised the coast, undid and redid the stroke, drew a ridge and valley and used the drainage preview. The new-game screen gave way to the film within 2.8 s. Worldbuilding was available between 35 and 44 s including the film. Chose nature, paused and replayed First life, then skipped ahead. A progress card was visible at 1.2 s and naming by 7.3 s. Both automatic checkpoints appeared.

In Chronicles at one week per second with earned jumps, I visited Ollauto down to street level and Glerrox via the Record. Timber fell from 300 to 263 after planting. No reward. A salt pan cost 12 Mana, nearby output rose from zero to 299, and the earned jump from year 6 to 36 showed Ollauto then and now. A trader mentioned the salt. The Record explained specialization and later recorded new food practices.

Bread for all ran 20 fed seasons without a cast. No Acumen or weather bonus. Compared three wind directions and spent 10.5 Mana on rain. The final history showed 31.7 person-months gained. Glerrox gained 0.2% against a 2% goal and earned no jump. The Lean years rite later met its goal as Ollauto grew from 377 to 395.

**Agency remains mixed.** The Way Stays Open awarded 9 Mana and 1 Acumen for 20 successful seasons on the salt route in years 75–80 with no action during the challenge. The earlier pan may have helped. Growth and delivery goals can succeed for independent reasons. Observe whether she credits herself, the settlements or chance. No reward, rarity, terrain or simulation rules changed.

## Cloud checks

On the earlier biome sprint's v67 fixtures at 300 km, the flash tool sampled four seconds per speed, 1280 × 720, ordinary flashes, 59–60 fps in the final run. In speed order (one season, then 1, 3, 10 and 30 years per second), peaks in flashes per second were as follows.

| Seed | Baseline | First trial | Final |
| --- | --- | --- | --- |
| 22 | 6 / 2 / 0 / 0 / 0 | 0 / 1.5 / 0 / 0 / 2 | 0 / 0.5 / 0 / 0 / 0 |
| 24 | 10 / 2 / 5 / 6 / 7 | 8.5 / 0 / 0.5 / 0.5 / 0.5 | 0.5 / 0 / 1 / 0.5 / 1.5 |

Slowed the visual sample of natural storms from 1.5 to 0.1 then 0.02 storm days per second. Live weather, player casts and the world clock retain their rates. High-speed fronts now move much less. Captures use uncapped tool speeds outside the player session. Weather varies, and these short passes do not establish safety in all conditions. High graphics at 1 and 300 km gave GPU samples of 11.15 and 5.41 ms on 22, 7.40 and 7.83 ms on 24. No obvious missing terrain. No matched full terrain benchmark.

## Final verification and limits

- Clean standalone launch showed the emblem by 8.4 s and the explanation by 20.7 s. Windows still reported a temporary unresponsive window. The menu appeared between 76.5 and 81.7 s. Warm restart with skip reached the menu by 11.5 s. Skipping formation gave a progress bar and worldbuilding by 14.6 s from Create. A later Record-to-village visit showed fields by 5.4 s.
- The first capture sequence stopped early. On the clean export, timing from the final “Leave it to nature” click, the dialog was visible at 178 ms and the globe uncovered by 260 ms. Repeating from the automatic checkpoint showed the dialog at 215 ms, transition by 283 ms and visible movement by 352 ms. These are wall-clock screenshot bounds. No sustained Age of Life stall reproduced. Skipped to naming, chose Chronicles and checked the illustration. The earlier Chronicles session ran about 30 minutes including reading and pauses, alongside headless checks. Reopened its named year-45 save in the final export, verified the earned jump, dates, weather names and resized illustration, and ran to year 46. Save format remains 67, reader floor 64.
- Hygiene, launcher, 713 native and 297 checked tests passed. Native took 201 s initially, 214 s with seven workers during play, 185 s alone. Checked took 90 then 89 s alone, still slow. The default-world save replay alone took 78 s. Rebuilt goal tests passed, as did all ten food and sea cases. Maritime contact and beast coverage came from tests, not a sighting in this session. A first focused command had reused an old test executable. Rebuilt with `Invoke-SCons -Arguments` and checked timestamps.
- Script check, smoke (7 s), opening (48 s) and flow (238 and 246 s) passed. The first opening test hung after an early autoload reference, fixed by loading the dependency at runtime. Headless shutdown logged ObjectDB and RID leaks and one resource still in use. No standalone crash. After the last display-clock change, 21 focused storm tests, the captures and standalone checks ran. The full suites predate that change.
- **Audio remains inconclusive.** Passed at 69 s, failed at 68 s alone. Heavy rain RMS was 0.092 versus medium 0.107 in 0.8 s samples, compared with 0.216 versus 0.057 on the passing run. Both audible, neither clipped. No mix change. The 36 creature-call samples alone request 45 s against a 25 s stage reference. No timing thresholds changed. No independent listening review.

Local evidence under `build/` includes `prep-check.jpg`, `age-final0.jpg`, `age-final1.jpg`, `elapsed*.jpg`, `forest-result.jpg`, `salt-outcome.jpg`, `bread-last.jpg`, `route-record.jpg`, `weather-final.jpg` and `weather-after.jpg`, `help-settled.jpg` and `resumed-portrait.jpg`, `resize-after.jpg` and `resumed-goals.jpg`. Flash captures and timing logs are under `cloud22`, `cloud24`, `after22`, `after24`, `final22` and `final24`. Keep these, test saves and screenshots local.
