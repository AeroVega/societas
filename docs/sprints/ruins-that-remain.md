# Ruins That Remain

Every mark the simulation leaves on the land is now a ruin that keeps what it was and why it ended. A burned village, a village a war front left and the old riverbank site of a flood each carry the entry of the record that tells their ending, a clue that outlives that entry, the people's wall material, the size of the place, what outlasts houses (roads, field banks, terraces, canal beds, landings, a palisade or stone wall line) and any later people that settled beside it. They wear by years since the ending, material and land: fresh and scorched, weathered, overgrown, a low mound, a trace, then nothing. They are drawn as models close up (with the cause's own mark and the works that outlast the houses), as quiet broken rings from the regional zoom out, and every one can be pointed at and clicked. Nothing about them touches the economy or the score.

The brief this sprint started from is in the history of this file (`ruins-that-remain-kickoff.md` at `1689a59`). The plan that fixed the decisions is [ruins-that-remain-plan.md](ruins-that-remain-plan.md); its "Ways a place ends" table is the list the brief asked for.

## Vision

When a people leaves a place, the place should keep the evidence. Sprint 8 introduced an inspectable old village site linked to the flood record. Use that saved history to give old sites a physical presence. Ruins weather, fill with growth and sink into the land over decades and centuries; the paths, terraces and canal beds a people made outlast their houses; and a later people who settles nearby may reuse, avoid or build over what is there. A player pulling back over a region should be able to read, from the land alone, that someone lived here and roughly how long ago.

The [design notes](../design-notes.md#a-world-with-memory) set the rule: memory is causal, not decorative. Every ruin traces to a real abandonment or event in the simulation. Do not scatter old stones to make a map look old.

## Environment and matched inputs

| Item | Value |
|---|---|
| Source commit | `main` at `1689a59` (Refine the Part 2 interface and landscape, #52), with this sprint's changes uncommitted on top |
| Windows build | 10.0.26300 (Windows 11 Home) |
| Engine | Godot 4.7.2 stable (`ed1daf0bf`), Vulkan Forward+, High (`--graphics=2`), 1920 × 1080 windowed for captures, 2560 × 1440 fullscreen for the benchmark |
| Hardware | AMD Ryzen 7 7800X3D, AMD Radeon RX 9070 XT, 31 GB RAM |
| Seed | world seed 22, watched from the start of Part 2 with no player commands (the history Peoples You Can Tell Apart wrote; seed 1 still never parts into a second people) |
| Saves | written by `build/sim_tests -tc="peoples you can tell apart: write*" --no-skip`, now at **save version 20**. y600: 10,201,299 B, SHA-256 `9d8324dc…d900a`. y900: 10,282,537 B, `de5e0a70…2527`. y1100: 10,351,049 B, `2ae45894…cfa13`, committed as [peoples_apart_y1100.societas](peoples-you-can-tell-apart/peoples_apart_y1100.societas) |
| Captures | `tools/ruins-that-remain.ps1`, driver [ruin_shots.gd](../../game/scripts/ruin_shots.gd), into [ruins-that-remain/](ruins-that-remain/) |

The y1100 save in the Peoples You Can Tell Apart folder was regenerated at version 20 (it now holds the ruins), so the SHA in that report, `8b28a64c…`, belongs to the version 19 file at `aac0ad8` and no longer matches the file in the folder. The new build refuses version 19 saves ("this version loads only version 20"), so no old save can be opened here.

## Ways a place ends

Listed from the code at `1689a59` before the change (the full table, with where in code, is in the [plan](ruins-that-remain-plan.md#ways-a-place-ends)). Only the first four empty or scar a settled place.

| Ending | What is kept | Ruin? |
|---|---|---|
| Raid burns a village that stays | the raid's record entry; a `Burned` mark | **Yes, raid, burned:** the scorched place the people still live in ("Burned village") |
| Raid empties a village and the survivors flee | the same entry; a burned and a left mark | **Yes in code, never in play:** with today's constants the stores left after a raid are always above the 0.3 flight threshold, so no scripted history reaches it |
| War front leaves a village | the war entry and its peace entry; burned and left marks | **Yes, war, burned:** "Village left in war" |
| Flood the people remember: the village moves above the flood line | "Above the flood line" (kept for six hops of record trimming); a permanent `OldVillage` mark | **Yes, flood:** "Old village site", tied to the story |
| Hunger emigration; pioneers and splits | entries for the new place; the origin stays | No: nothing is emptied |
| Band and camp moves | "The band moves camp" | No: portable shelter |
| River moves, a landing left dry | the river entry, the old bed | No ruin of its own. A dry landing is drawn only as a *work* of a ruined village that had a river or sea link |
| Eruptions and earthquakes; trade routes closing | an entry; route state for ten years | No |

So the brief's "empty granaries after hunger" and "a dry landing after a river moves" have no ruin source in the simulation. The emptied granary is drawn on a raid ruin of a village of level 1 or more (the raid's take), and the dry landing as a work, and the report does not claim more. All three causes that exist (raid, war, flood) occur in the y1100 save.

## What a ruin is

A ruin is a `Mark` ([peoples.h](../../sim/core/include/societas/sim/peoples.h)); the rule is [ruins.h](../../sim/core/include/societas/sim/ruins.h) and [ruins.cpp](../../sim/core/src/sim/ruins.cpp).

**Saved per ruin, at the ending:** cause (raid 0, war 1, flood 2), `burned`, wall material (daub, timber, mud brick, stone), size (level, homes), the works that outlast houses (bits: road, fields, terraces on land above 600 m, canal, landing, palisade or stone wall), the land's `reclaim` (0 dry basin and cold, to 1 warm wet forest, from rain and temperature), the record entry id, a clue, and the first later settlement beside it (years, people). A burning and a leaving at one cell and year are one mark.

**Ageing.** `ruin_stage(years_since, material, reclaim)` gives a stage (Fresh, Weathered, Overgrown, Mound, Trace) and the progress in it. A material has a speed in effective years per year between dry (reclaim 0) and wet (1), and a stage ends at an effective age:

| Material | Speed, dry to wet | Stage ends at effective age (Fresh, Weathered, Overgrown, Mound, Trace) |
|---|---|---|
| Daub | 0.25 to 1.6 | 6, 40, 240, 420, 800 |
| Timber | 0.30 to 2.5 | 6, 30, 160, 300, 600 |
| Mud brick | 0.08 to 3.0 | 6, 40, 150, 300, 600 |
| Stone | 0.25 to 2.0 | 15, 100, 400, 900, 1800 |
| Works (roads, banks, terraces, beds, landings) | 0.06 to 0.5 | 30, 200, 800, 1800, 3600 |

Timber rots fastest; mud brick slumps in the rain and keeps in a dry basin; stone lasts. A ruin is gone when its houses and its works are both past their trace, so a road bed or a field bank can remain a few centuries after the houses are mounds. In the captures below: daub on wet land (reclaim 0.59) is overgrown within 100 years and a mound by 400; the same daub on dry land (0.13) is cracked walls at 100 years and still footings at 400; stone on dry land (0.24) is standing walls at 200 years and half-buried at 400.

**Materials in the saves.** The three saves hold daub and stone ruins in quantity, four timber ruins (two on wet land, 700 to 900 years old and at their trace; two on dry land, one house each) and **no mud brick ruin**. The y1100 inventory ([ruin_inventory.json](ruins-that-remain/ruin_inventory.json)): 236 ruins (raid 36, war 173, flood 27), of which 22 war ruins are stone, all dry. There is **no wet-land stone ruin** and no mud brick ruin anywhere in the three saves; the ageing sequence below therefore uses daub on wet and on dry land, stone on dry land and timber on dry land, and does not fabricate the missing cases. Stone and timber in the wet, and mud brick, are covered by the native ageing tests only.

**Storage.** Every ruin costs **209 bytes saved** (about 276 in memory with its clue), measured by the native test "what a mark costs to keep". The cap is `ruins::kMaxRuins = 384`: **78 KB at the cap**, under 1% of a 10 MB save. Over the cap the least important go first (raid and war ruins before flood sites, the oldest first, a site tied to a story last); a ruin whose houses and works are both past their trace is dropped in the yearly pass. The y1100 save grew by 60,316 B against its version 19 form (236 ruins). The fixed 40-year fade is gone: a mark is now evidence for as long as there is anything left of it.

**Save version.** 20. The new build reads only version 20.

## What outlasts a town

Road beds (toward the nearest living place or other ruin), field banks, terrace banks, canal beds, landing posts (or a dry landing, where the water has gone from it) and the collapsed courses of a stone wall are drawn by the works' own, slower stage and thin as they age. In the ageing sequences the works are still listed and drawn when the houses are mounds (daub on wet land at +400 years: low mounds, with "a road bed, field banks, terraces and a palisade line" still plain). A palisade's timber is not drawn: it has rotted away.

## What the player sees

- **Close up:** models by material and stage (`{timber,daub,mudbrick,stone}_{fresh,weathered,overgrown}`, one shared `mound`, a fading trace) in the people's own wall colour; the cause's piece (scorch and a breached wall after fire, silt fan and watermark after a flood, the emptied granary after a raid); the works. A living place on or beside a ruin's cell does not hide it: the footings are set outside the living place's ring. Asset review sheets: [causes](ruins-that-remain/ruins_assets_causes.png), [materials](ruins-that-remain/ruins_assets_materials.png), [works](ruins-that-remain/ruins_assets_works.png).
- **Regional and farther:** a quiet, desaturated broken ring (grey, blue-grey for flood, darker for burned), fading with the stage. It is not a settlement clearing and not a trouble badge.
- **Click-through:** every drawn ruin can be hovered and clicked: a title by cause ("Burned village", "Village left in war", "Old village site"), "Left in year N · about M years ago", the people, "What is left: …", a later layer if any, and a click opens the record as before.

## Captures

All at High, 1600 px wide, in [ruins-that-remain/](ruins-that-remain/). Labels are off except where noted.

**Each cause that occurs** (y600, the youngest ruin of each cause, close, and with the tip the pointer shows):

| Cause | Still | With its tip | What it shows |
|---|---|---|---|
| Raid (burned, stone, dry land, 24 years ago) | [cause_raid](ruins-that-remain/cause_raid.png) | [tip](ruins-that-remain/cause_raid_tip.png) | roofless stone-walled footings with fallen beams, two scorched patches; tip "Burned village", clue "raided in year 577 by the Bibi: 2 people died, and it burned" |
| War (daub, dry, left this year) | [cause_war](ruins-that-remain/cause_war.png) | [tip](ruins-that-remain/cause_war_tip.png) | scorched daub boxes, scorch, field banks and a road bed; tip "Village left in war", record "War: the people and the Bibi" |
| Flood (daub, dry, 10 years ago) | [cause_flood](ruins-that-remain/cause_flood.png) | [tip](ruins-that-remain/cause_flood_tip.png) | pale empty houses on sand; tip "Old village site", record "Above the flood line…" |
| Flood on wet land (62 years ago) | [cause_flood_wet](ruins-that-remain/cause_flood_wet.png) | | overgrown footings with trees growing inside |

Each tip's title, year and age match the ruin's record entry and clue (the sidecar [ruin_causes.json](ruins-that-remain/ruin_causes.json) holds both texts side by side).

**Century by century** (y600, then the save plays on for 400 years; the same real site at +0, +100, +200, +300, +400 years, left to right and top to bottom; a dark tile would mean nothing is left):

| Site | Sheet | Stage at +0, +100, +200, +300, +400 years |
|---|---|---|
| Daub, wet land (reclaim 0.59), left year 600 | [ageing_daub_wet](ruins-that-remain/ageing_daub_wet.png) | scorched walls; footings under growth; footings; footings; low mounds |
| Daub, dry land (0.13), left year 601 | [ageing_daub_dry](ruins-that-remain/ageing_daub_dry.png) | scorched walls; cracked walls, roofs fallen in; footings under growth ×3 |
| Stone, dry land (0.24), 3 houses | [ageing_stone_dry](ruins-that-remain/ageing_stone_dry.png) | scorched stone walls; standing walls, roofs gone ×2; half-buried in growth ×2 |
| Timber, dry land (0.28), 1 house, already 68 years old | [ageing_timber_dry](ruins-that-remain/ageing_timber_dry.png) | rotted posts and hollows ×3; low mounds ×2 |

The later tiles show new ruins of later wars beside the site; the sim goes on. Data: [ruin_ageing.json](ruins-that-remain/ruin_ageing.json).

**A later people beside an older site** (y900): a Hihihi village left in year 527 (stone, now half-buried), and a Bibi town of 2,679 people settled on the ground in year 599. [resettled](ruins-that-remain/resettled.png) shows the living town and the old footings beside it, [resettled_tip](ruins-that-remain/resettled_tip.png) the tip: "Village left in war · about 375 years ago · Home of the Hihihi · … Later, the Bibi settled beside it in year 599". The case is chosen for a different people settling 30 or more years after the ending, not the other side of a war taking the ground the same season.

**Regional views** (y1100): [labels off](ruins-that-remain/regional_1.png), [labels on](ruins-that-remain/regional_1_labels.png) over the part of the homeland with the most ruins among living villages, and the [middle zoom](ruins-that-remain/middle_1.png). Only one regional centre was found (no flood site was more than 0.15 radians from it).

## Checks

- **Native** ([ruins_test.cpp](../../sim/tests/sim/ruins_test.cpp) and [memory_test.cpp](../../sim/tests/sim/memory_test.cpp)): stages only advance with years in every material and land; timber rots first, stone lasts, mud brick slumps wet and keeps dry; the worked examples; a ruin is gone when houses and works are gone; a raid makes one ruin with its record entry and clue; the same raid makes the same ruin and it round-trips through save and reopen; a mark with every field set round-trips and corrupt ones are refused; a war ruin traces to its war entry; a later village is kept on the ruin; the cap evicts raid and war ruins before flood sites; the flood's old site keeps its record, clue and works and outlasts 240 years; what a mark costs.
- **Full native suite, run alone:** 357 test cases passed, 0 failed, 49 skipped (2,847,221 assertions), 3 min 46 s.
- **The view-side check** (`tools/ruins-that-remain.ps1 -Stages check`, [ruin_shots.gd](../../game/scripts/ruin_shots.gd)) on the real y1100 save, and again after the save plays 200 more years: every mark in the snapshot has a record id and a clue and an account of what is left; every mark has its own laid-out ruin slot and every ruin slot has a mark; every drawn ruin has a site and is in the pointer's list with a tip of at least three lines; no ruin site is left without a mark. At the save 236 marks, 236 ruins drawn, 0 problems; 200 years later 258 and 0 problems. All 236 record entries were still held in the record. The first run found a real fault: a ruin that had worn away left its position in `ruin_sites` behind (a stale entry, not a drawn ruin). Fixed in [places_view.gd](../../game/scripts/places_view.gd) (the sites are pruned to the marks), rechecked.
- **Smoke and flow tests** (`tools/smoke-test.ps1 -NoBuild`, the DLL built from the current C++): passed (smoke PASS, flow PASS). The flow test checks the ruin tip's title and lines and that an old village site draws as a ruin through one path.

## Costs

**Storage:** above. 209 B a ruin, 78 KB at the cap of 384, 60 KB for the 236 ruins of the y1100 save.

**Frame time.** The new build cannot open a version 19 save, so the same save cannot be loaded by both builds. The comparison is `main`'s build (a scratch worktree of `1689a59` with the DLL built in the main checkout from that commit, loading the version 19 y1100 save from the Peoples You Can Tell Apart report, SHA `8b28a64c…`) against this branch (its own DLL, loading the version 20 y1100 save with 236 ruins). Both are the same seed 22 history to year 1100: 192 villages, seven peoples. The `main` world holds only the marks the 40-year fade kept and the flood sites; this one holds 236 ruins, every one within the 1,300 km region patch. `tools/benchmark.ps1 -Part2Save`, High, 2560 × 1440 fullscreen, the Part 2 segments, alternated: `main` 2 runs, branch 2 runs (`main` run 1 timed out at 1,200 s with no report and was discarded; it was run first, before any other, and the next `main` runs finished in 3 minutes). Values are run 1 / run 2 (`main`: its second and third completed runs).

| Segment | `main` avg fps | branch avg fps | `main` 1% low | branch 1% low | `main` GPU ms | branch GPU ms |
|---|---|---|---|---|---|---|
| 1 season/s, homeland | 79.2/77.8 | 75.9/75.6 | 16.2/14.0 | 16.0/17.6 | 9.1/9.2 | 9.3/9.3 |
| 1 year/s, homeland | 79.5/78.6 | 75.6/76.4 | 19.4/20.8 | 16.3/18.0 | 9.7/9.5 | 9.9/9.8 |
| 3 years/s, homeland | 82.1/82.7 | 68.8/74.5 | 20.3/21.1 | 18.8/24.1 | 9.4/9.4 | 10.6/10.3 |
| 10 years/s, homeland | 76.4/76.3 | 64.5/73.3 | 25.8/23.8 | 22.2/29.6 | 9.9/10.0 | 11.2/10.4 |
| 30 years/s, homeland | 94.3/100.5 | 74.9/91.6 | 23.7/25.3 | 21.2/33.9 | 8.6/8.1 | 10.6/9.0 |
| 30 years/s, planet view | 177.1/179.9 | 161.5/167.7 | 63.0/65.4 | 61.0/58.5 | 4.9/4.9 | 5.0/4.9 |
| 1 year/s, rain armed | 80.7/81.8 | 67.0/66.4 | 15.1/17.9 | 18.5/18.2 | 9.0/8.9 | 10.3/10.3 |
| 1 year/s, river tool armed | 88.8/90.0 | 75.5/77.3 | 22.5/26.6 | 22.8/22.9 | 8.9/8.8 | 10.0/9.8 |
| 1 year/s, close-up | 75.6/75.6 | 77.7/76.7 | 23.0/22.1 | 19.0/16.6 | 9.9/10.0 | 9.2/9.2 |
| 1 year/s, regional | 94.1/92.0 | 80.6/81.8 | 28.4/14.3 | 36.1/35.3 | 8.4/8.5 | 10.0/9.9 |
| overall | 92.8/93.5 | 82.2/86.1 | 20.7/19.9 | 20.0/20.6 | | |

- **What it shows:** with 236 ruins, the branch draws 0 to 1.5 ms more GPU time a frame on the homeland views, about 1.5 ms more at the regional zoom, and the average frame rate falls 10 to 15% there (for example regional 93 to 81 fps). The close-up view is level (77 against 76 fps, and 0.7 ms less GPU), and the planet view is within noise. The snapshot build is the same (14.4 ms) and so is the sim tick. The costs are GPU time: the ruin models at the middle and regional zoom and the rings.
- **Uncertainty:** the DLLs differ, and so do the saves (the `main` world has few ruins and the branch's has 236, plus the `main` ruins' own cost); the effect of the ruins alone cannot be separated from that. The runs spread by 10 to 15 fps in places on the same build (the branch's 10 years/s segment is 64.5 then 73.3, and the `main` regional 1% low is 28.4 then 14.3), and the machine ran slower than during the earlier sprint's captures (this table's `main` runs at 75 to 94 fps, where Peoples You Can Tell Apart's `main` ran at 95 to 117 on the near views), so absolute numbers do not compare across sprints. Only the order is trustworthy: the branch is slower by roughly 1 ms of GPU time on most near views.
- **The 1% lows are inherited.** Both builds sit at 14 to 36 fps on every near segment, from the 14 ms snapshot build of a 192-village world. The ruins neither caused it nor address it.
- **No optimisation rounds were run.** The cost is a plausible, small one for 236 ruins in the largest world the saves hold; at 81 fps for the regional view there is no player-facing slowdown to chase, and there is no fps threshold (see the shared direction). The ruin models share the scenery path; where this would first bite is a world that keeps the cap of 384 ruins in view at once.

## Reading the captures without labels

The question: can a new player tell old from living, and say roughly when and why a place was left?

**Old from living: yes.** Close up, a living place has roofed round, steep or gable houses with people, fields and a paved clearing; a ruin has roofless walls with fallen beams, footings full of grass and trees, or low green mounds, and never a roof, a person or a field in rows. In [resettled](ruins-that-remain/resettled.png) the living town and the overgrown footings beside it are told apart at a glance. From the regional zoom out, a living place is a warm pale clearing with orange specks, and a ruin is a thin grey broken ring: [regional_1](ruins-that-remain/regional_1.png) separates them with the labels off, and a ring is not a badge.

**Roughly when: partly.** The stages give four readable steps: scorched walls and beams (decades), cracked walls without roofs, overgrown footings, mounds. The line between "overgrown" and a "mound" is not clear without a comparison, and a stone ruin looks the same from 100 to 300 years (standing walls, then half-buried). A player can say "recent" and "very old" but not "about three centuries". Fresh ruins are roofless boxes with brown fallen beams on pale ground; without the labels they might be read as unfinished or lived-in enclosures until the player sees a living house for contrast.

**Why: weakly, from the land alone.** Fire reads (scorch patches, dark beams; raids and wars look alike, which is true to the simulation: both burn). A flood's silt fan and watermark are not legible: they are pale on pale ground and under growth, and in the dry flood capture a flood site reads as empty houses. The emptied granary (a small open ring) is easy to miss. The cause is told reliably only by the tip. This is the weakest part of the sprint.

**Fix round (one, bounded).** The first captures showed pure black scorch patches that looked like holes in the ground, stayed black for centuries, and fresh daub ruins that were as bright and orange as a living village. Changes in [scenery.gdshader](../../game/assets/shaders/scenery.gdshader) for ruins only: char is dark ash rather than black and greens over with age; every ruin is a little greyer and darker than a living place even when fresh. The captures above were taken after this. The stale `ruin_sites` entries were also fixed (see Checks). Remaining: flood marks that do not read (below).

## What was not done

- **No new player has seen the stills.** The verdict above is the developer's reading.
- **The flood's cause does not read from the land.** The silt fan and watermark need more contrast against pale ground and under growth (a darker, damper silt, or a more obvious watermark band on a surviving wall); that is a change to the `silt_fan` model in `societas_art.py`, not to the shader.
- **No wet-land stone, no mud brick, and only old timber ruins exist in the saves,** so those ageing cases are covered by the native tests only.
- **Two ruins of one cell, year and kind share a site key** (17 of 236 at y1100: a hex that held two villages of one people left in the same war). Each has its own slot and footings, but the pointer finds only one position for both, so one of the two is not individually pointable. Both tips read the same.
- **The raid-and-flee ruin cannot occur** under today's constants (see Ways a place ends).
- **The captures show the homeland patch only;** ruins far from it, and the far clusters beyond 560 km, were not captured.
- **Frame time:** the comparison above is across builds and saves, not ruins alone; the cap of 384 ruins in view at once was not tried.

## What the next sprints can add to the same sites

- **Faith:** `PeopleLook.faith` and the shrine hook in `places_view.gd` can mark a ruin whose people held a belief (a sacred ruin: an altar or standing stone among the footings, drawn from the mark's `people` and its `myth`). A mark already carries `myth` for flood sites, which is the thread to a story.
- **Myths:** a ruin that a story names (the flood's "The year the river rose…") is already evicted last from the cap; more stories can name sites the same way, and the clue can carry a line of the telling.
- **Disasters:** the three causes are an open enum. A volcano or an earthquake that empties a place should add a cause (ash and a buried floor, a fallen wall line), a clue, an `importance` and its own mark model; the record id and the works already come from the same path. A place remembered for a disaster that left no ruin (a river that moved) needs the sim to leave a mark first.
- **The record:** `Mark::record` is the entry that tells the ending, and `later_years` and `later_people` give the first layer. A second or third layer, or a "built over" case, extends the same fields.

## Handoff note

Not committed. Files: the sim, art and view changes from the three earlier parts, plus this part's [ruin_shots.gd](../../game/scripts/ruin_shots.gd), `--ruin-shots` in [automation.gd](../../game/scripts/automation.gd), [ruins-that-remain.ps1](../../tools/ruins-that-remain.ps1), the shader fix, the `ruin_sites` pruning in [places_view.gd](../../game/scripts/places_view.gd), the captures in [ruins-that-remain/](ruins-that-remain/) and the regenerated y1100 save. The native suite and the smoke test ran after the last code change (the shader fix, the `ruin_sites` pruning and the driver); the capture and benchmark runs followed it.
