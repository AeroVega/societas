# Peoples You Can Tell Apart

A people's places now take a look worked out from its own history: the roof form its climate asks for (or its parent's, while it is young), walls and roofs of what its land offers, and colours and wall wash inherited down its line and drifting with the centuries apart. A borrowed practice's works carry the lender's colours, and a well-known trading partner lends an accent. At the regional zoom, with labels off, a town now reads in its people's roof, wall and trim colours. The pale clearing used to look the same for every people. Close up, the models show round, steep, flat or gable roofs and the plough's strips. The look is derived from saved state and never saved itself, so a reopened save looks the same. Peoples in contact that are not close kin never match by accident.

The brief this sprint started from is in the history of this file (`peoples-you-can-tell-apart-kickoff.md` at `aac0ad8`). The plan that fixed the traits and the interfaces is [peoples-you-can-tell-apart-plan.md](peoples-you-can-tell-apart-plan.md).

## Environment and matched inputs

| Item | Value |
|---|---|
| Source commit | `main` at `aac0ad8` (Refocus development guidance and simplify society rules, #50) |
| Engine | Godot 4.7.2 stable (`ed1daf0bf`), Vulkan Forward+, High (`--graphics=2`), 1920 × 1080 windowed |
| Hardware | AMD Ryzen 7 7800X3D, AMD Radeon RX 9070 XT, 31 GB RAM, Windows 11 Home 10.0.26300 |
| History | world seed 22, watched from the start of Part 2 with no player commands, saved paused ([look_history_test.cpp](../../sim/tests/sim/look_history_test.cpp), [tools/peoples-apart.ps1](../../tools/peoples-apart.ps1)) |
| Save | [peoples_apart_y1100.societas](peoples-you-can-tell-apart/peoples_apart_y1100.societas): year 1100, 7 peoples, 192 villages, 13 contacts; 10,290,733 B; SHA-256 `8b28a64c4f7121e54c14a76962a27d0496c0b2dcf67061f148985b82536dd95d` |
| Captures | `--look-shots=<dir> --save=<save> --stage=audit\|recognition` ([look_shots.gd](../../game/scripts/look_shots.gd)); `main` in a scratch worktree of `aac0ad8` with its own build, the branch in this one, the same save |

Note (Ruins That Remain): the committed save was regenerated at save version 20 and now has SHA-256 `2ae45894b3aed1cbe18b2a0e64c07d8e41e5a92283f08abc93937c369fdcfa13` (10,351,049 B). The SHA and size above are for the version 19 file at `aac0ad8`.

### Why seed 22

At `aac0ad8` the default world (seed 1) stays **one people for 2,500 years**. Since #50 keeps every group within the 1,500 km known land, the 192-village cap fills that land before any cluster is out of touch long enough to part. Of the seeds surveyed (1 to 8 to year 2500, 9 to 16 to 900, 17 to 80 to 1200), only 22, 28, 45, 53, 54 and 74 ever hold more than one people, and only seed 22 reaches seven. That is a finding about the society rules, not this sprint's work. A player on most worlds will never see a second people, so this sprint's work shows only where peoples part. [The audit](peoples-you-can-tell-apart/audit.md) has the survey.

The seven peoples at year 1100:

- **Sharing a parent:** 3 and 4 are daughters of 1. 5 and 6 are also daughters of 1, and 1 and 2 are daughters of 0.
- **Heavy contact:** 0 and 1 have traded since year 188, with go-betweens at full (`familiar` 1.00) and 1,464 food carried in the last year.
- **Isolated:** 5, a single village of hunters that has never traded (`familiar` 0 with both neighbours).

## The audit

[audit.md](peoples-you-can-tell-apart/audit.md) records `main` at close, middle and regional range. In short:

- **Buildings did not differ.** Every people had the same models and colours, apart from the biome palette.
- **Fields, roads, banners and ancestry did not differ.** Nothing showed a daughter's descent or a borrowing.
- **At the regional zoom only the land differed.** A town was a pale clearing with a few specks.
- **What did differ** was the land itself, the palisade rings and the practice works close up, and the territory overlay when the player turns it on.

## The traits

The core works out every people's look in `people_looks()` ([look.h](../../sim/core/include/societas/sim/look.h), [look.cpp](../../sim/core/src/sim/look.cpp)) each time it publishes a snapshot. Each `society.peoples[i]` carries it as `look`, a 16-float array (layout in the plan). Nothing in it is saved and nothing knows the player. The view only gives the traits their pigments ([people_look.gd](../../game/scripts/people_look.gd)).

| Trait | Inputs | Rule | Shown by |
|---|---|---|---|
| Land (shared input) | the people's settled villages' rain and temperature, weighted by population | `forest = economy::forest_index(rain, temp)` | — |
| `wall` | land; villages' `stone` bits | most villages built of stone, or `forest < 0.25` and rain ≥ 350 mm: stone; `forest < 0.25`: mudbrick; `forest ≥ 0.6` and below 8 °C: timber; else daub | the `daub` slot of every building (wall colour), 30% of `timber`; earth walls for a mudbrick people's stone-built defences |
| `roofing` | land | below 0 °C with 300 mm: turf; `forest ≥ 0.5` below 6 °C: shingle; under 350 mm: earth; else thatch | the `thatch` slot (roof colour) |
| `roof` | land; way of life; parent's look; `drift` | below 2 °C steep; dry and warm flat; hot, or herders and foragers, round; else gable. A daughter keeps her parent's form while `drift < 0.35` | the building variant (`hut/settled_steep`, `town_house/cottage_round`, …) |
| `drift` | years since the people parted from its parent | `(now − founded) / 600`, clamped to 1 | how far the lineage colours have moved |
| `hue`, `wash`, `trim_light` | lineage; the world's seed | the first people's from the seed; a daughter's are her parent's, moved by `drift × span` in a direction fixed by her id (spans: hue 0.30 turns, wash 0.55, trim 0.55) | trim (`paint`) colour; wall lightness; trim lightness |
| `accent_hue`, `accent_from` | contacts' `familiar` | the partner with the highest `familiar` ≥ 0.4 lends its hue; otherwise its own hue turned half round | `cloth` on banners |
| `practice_from[p]` | `learned_from[p]` while the practice is used | the people it was learned from, else its own | that practice's works take the lender's colours |
| strangers kept apart | contacts; lineage | in contact, not close kin (`speech_apart ≥ 0.5`), hue within 0.08 and trim within 0.2: the later id's hue steps 0.10 away (12 passes), then its trim lightness | — |
| `faith` | — | always −1: reserved | the marked hook in `places_view.gd`'s shrine placement |

The seven peoples' looks at year 1100 (`build/sim_tests -tc="peoples you can tell apart: print*" --no-skip`):

| People | Parent | Roof (from) | Wall | Roofing | Wash | Hue | Trim light | Accent from | Drift | Practices learned from |
|---|---|---|---|---|---|---|---|---|---|---|
| 0 | none | round (own) | daub | thatch | 0.63 | 0.99 | 0.79 | 1 | 0.00 | own |
| 1 | 0 | gable (own) | daub | thatch | 0.88 | 0.78 | 1.00 | 0 | 1.00 | own |
| 2 | 0 | round (own) | daub | thatch | 0.71 | 0.16 | 0.98 | 1 | 1.00 | granaries from 0, plough from 1 |
| 3 | 1 | round (own) | daub | thatch | 0.73 | 0.79 | 0.88 | 0 | 0.37 | granaries, canals and palisades from 1, plough from 0 |
| 4 | 1 | gable (1's) | stone | thatch | 0.88 | 0.87 | 0.99 | 0 | 0.31 | granaries, canals, plough, palisades from 1 |
| 5 | 1 | gable (1's) | daub | thatch | 0.85 | 0.77 | 1.00 | own | 0.21 | none |
| 6 | 1 | gable (1's) | daub | thatch | 0.89 | 0.82 | 0.94 | 3 | 0.12 | granaries from 1 |

Roof forms read as the rules intend: 3 has parted far enough (drift 0.37) to take its own land's round roof, while 4, 5 and 6 still keep their parent's gable. 0 and 1 are in contact and long parted, so the stranger rule holds their hues apart (0.99 and 0.78). Trim lightness crowds near the top (five peoples at 0.94 or more): each daughter's drift is clamped at 1, so lightness separates fewer peoples than it could (see [What was not done](#what-was-not-done)).

### Where each shows

- **Buildings** (huts, cottages, timber houses, storehouses, halls): roof form by variant. Wall and roof colours come from the people's `people_look` row, read through the village's group id (`village_people`). There is no new layout when a colour changes.
- **Practice works** (palisades, walls, canals, the plough team, drying racks, stores) and the **banner** at a hall or chief's seat carry the people id in their seed (flag `STYLED`). A borrowed practice carries the lender's id.
- **Fields:** a village that uses the plough lays its fields as parallel strips with one heading; one that uses canals lays square fields on a grid along the canal runs. Otherwise the old ring of plots.
- **The ground** (`region_body.gdshaderinc`): texture H already holds each cell's people. The settled clearing takes a small mosaic of the people's roof, wall and trim colours, strongest in the built-up core. The farmland quilt runs in strips along the contour where the people mostly ploughs, and on a grid where it mostly uses canals. The tint fades in from the middle zoom (0.012 to 0.035 planet radii), so up close the models carry the look. Shared cells blend both peoples; land no people uses is untinted. The territory overlay draws on top unchanged.
- **The far clusters** beyond about 560 km take the people's wall and roof colours, by instance, from a small texture written in snapshot order.

## Inheritance and contact

- **Inheritance:** a daughter starts with her parent's colours and roof form. Her colours drift along her own line as the centuries pass, so cousins split 36 years apart (3 and 4) stay alike while lines parted for 900 years do not. Her roof form follows her own land once `drift` passes 0.35 (about 210 years). Her materials (wall and roofing) are her land's from the start: a people builds of what it has.
- **Practices:** a people that took a practice from a neighbour shows that practice's works in the neighbour's colours (people 3's canals, granaries and palisades are in people 1's). That is the matching detail, not the whole look.
- **Contact:** go-betweens bring an accent, the partner's hue on the banner's cloth.
- **Strangers:** peoples in contact whose lines parted long ago are pushed apart if their colours would match. Kin are not pushed, so they keep their family resemblance.

## Assets

Built in Blender 5.3 from [societas_art.py](../../game/assets/art/src/societas_art.py): 24 new variants, each with LOD0 and LOD1, using the existing slot conventions (walls `daub` or `timber`, roofs `thatch`, trim `paint`). The families were built in the running Blender through the MCP bridge and again in background Blender (`build.py`); the `.glb` files are byte-identical either way.

| Family | New variants | Triangles LOD0 / LOD1 |
|---|---|---|
| `hut` | `settled_steep`, `settled_flat`, `settled_round` | 192/28, 262/48, 132/38 |
| `town_house` | `cottage_*`, `timber_*`, `storehouse_*` × `steep`, `flat`, `round` | 124 to 344 / 38 to 70 |
| `hall` | `settled_steep`, `settled_flat`, `settled_round` | 312/28, 406/72, 228/38 |
| `crop_field` | `strip_ripe`, `strip_harvested`, `strip_fallow` (32 × 7.5 m) | 46/30, 306/102, 226/18 |
| `defences` | `earth_wall` (8 m run) | 228/34 |
| `town_props` | `banner` | 77/40 |

Previews: [huts and houses](peoples-you-can-tell-apart/roof-forms-huts-and-houses.jpg), [halls](peoples-you-can-tell-apart/roof-forms-halls.jpg), [LOD1](peoples-you-can-tell-apart/roof-forms-lod1.jpg), [plough strips](peoples-you-can-tell-apart/plough-strips.jpg), [earth wall and banner](peoples-you-can-tell-apart/earth-wall-and-banner.jpg).

Rebuilding the six families also rebuilt three older variants whose committed meshes predated A Richer Landscape's changes to the shared generator helpers: `hut/abandoned`, `defences/palisade` and `defences/stone_wall` (LOD0 492 → 504 triangles). They now match the generator again. The flat forms are heavier than their gable bases (up to 406 triangles for the flat hall against 280), and the round hall and storehouse are a little smaller than their rectangles.

## Captures

`main` on the left of each pair (`before-*`), the branch (`after-*`), same save, labels off:

| View | `main` | Branch |
|---|---|---|
| People 0, close | [before](peoples-you-can-tell-apart/before-people0_close.jpg) | [after](peoples-you-can-tell-apart/after-people0_close.jpg) |
| People 3, close | [before](peoples-you-can-tell-apart/before-people3_close.jpg) | [after](peoples-you-can-tell-apart/after-people3_close.jpg) |
| People 0, middle | [before](peoples-you-can-tell-apart/before-people0_mid.jpg) | [after](peoples-you-can-tell-apart/after-people0_mid.jpg) |
| People 2, middle | [before](peoples-you-can-tell-apart/before-people2_mid.jpg) | [after](peoples-you-can-tell-apart/after-people2_mid.jpg) |
| People 4, middle | [before](peoples-you-can-tell-apart/before-people4_mid.jpg) | [after](peoples-you-can-tell-apart/after-people4_mid.jpg) |
| People 0, regional | [before](peoples-you-can-tell-apart/before-people0_regional.jpg) | [after](peoples-you-can-tell-apart/after-people0_regional.jpg) |
| People 4, regional | [before](peoples-you-can-tell-apart/before-people4_regional.jpg) | [after](peoples-you-can-tell-apart/after-people4_regional.jpg) |
| People 6, regional | [before](peoples-you-can-tell-apart/before-people6_regional.jpg) | [after](peoples-you-can-tell-apart/after-people6_regional.jpg) |
| Territory overlay on | [before](peoples-you-can-tell-apart/before-overlay_regional.jpg) | [after](peoples-you-can-tell-apart/after-overlay_regional.jpg) |
| Where 0 and 1 meet | [before](peoples-you-can-tell-apart/before-meet_0_1.jpg) | [after](peoples-you-can-tell-apart/after-meet_0_1.jpg), [greyscale](peoples-you-can-tell-apart/after-meet_0_1_grey.jpg), [deuteranopia](peoples-you-can-tell-apart/after-meet_0_1_deut.jpg) |
| Where 1 and 3 meet | [before](peoples-you-can-tell-apart/before-meet_1_3.jpg) | [after](peoples-you-can-tell-apart/after-meet_1_3.jpg) |
| Where 2 and 3 meet | [before](peoples-you-can-tell-apart/before-meet_2_3.jpg) | [after](peoples-you-can-tell-apart/after-meet_2_3.jpg), [greyscale](peoples-you-can-tell-apart/after-meet_2_3_grey.jpg), [deuteranopia](peoples-you-can-tell-apart/after-meet_2_3_deut.jpg) |

The `people*` and overlay stills were taken with the final build. The `meet_*` stills and their greyscale and deuteranopia versions come from the previous capture round, before the ground tint was made to fade in from the middle zoom; at the regional distance the fade is complete either way, so they show what the game draws.

## Recognition and accessibility

**Recognition test: not run with a new player.** The protocol is in the audit: show the unlabelled `meet_*` and `people*_regional` stills, ask which towns belong together and why, and compare with `villages_by_people` in [shots_recognition.json](peoples-you-can-tell-apart/shots_recognition.json). The sprint's own reading of the stills is recorded here as the developer's, not a player's:

- **Before:** the only grouping cues were distance between towns and the land.
- **After:** towns read in a few families of colour, mostly orange or pale pink-cream, with one yellow. In [people 4's regional still](peoples-you-can-tell-apart/after-people4_regional.jpg), 4's towns in the centre and south read pale pink-cream; people 0's towns to the north read orange. From the stills alone most towns can be grouped, but some peoples share a colour family.
- **Kin may share a colour family, and the stills show it.** The lineage keeps daughters close to their parents, and some hues are close (1, 3, 5 and 6 sit between 0.77 and 0.82). Where kin share a colour family, the walls' lightness and the roof forms are what part them.
- **Each colour group was not traced to its people from the JSON.** The pairings above come from the developer's reading of the stills and the looks table, not from a check against `villages_by_people`. The recognition test should make that check.

**Colour vision** (Machado 2009 simulation, applied to the stills with a scratch script that is not in the repository):

- **Greyscale:** orange and cream towns separate by lightness. Same-lightness pairs such as 0 and 1 stay close, which they are as kin.
- **Deuteranopia:** orange, pink and yellow fall toward one yellow-tan. Only lightness then separates peoples at the regional zoom; up close the roof forms do too.
- **At the regional zoom, identity does not rest on hue alone,** but for a deuteranope it rests on lightness alone. The field pattern was meant to be the third cue there and does not read at that distance.

## Checks

- **Native tests** ([look_test.cpp](../../sim/tests/sim/look_test.cpp)), all passing:
  - identical inputs give identical looks;
  - one input changes only the traits its row names (land, a stone bit, a borrowed practice, a trading partner's `familiar`);
  - a daughter keeps her parent's form and colours, then drifts;
  - strangers in contact never match, and kin keep their resemblance;
  - the same state gives the same looks;
  - **a reopened save looks the same:** the seed-22 save is loaded, its looks computed, saved, loaded again and compared field by field.
- **Full native suite:** 340 passed, 0 failed, 48 skipped (alone on the machine).
- **Shaders:** the region shader first failed to compile at 33 varyings (limit 32). It now packs the river and current into one varying and carries the trim colour in spare lanes, and compiles; all captures above ran with it.
- **Save version:** unchanged. The look is derived, not saved.

## Cost

Focused comparison: the Part 2 benchmark (`tools/benchmark.ps1 -Part2Save`) from the seed-22 save, so all seven peoples' looks are drawn, High, 2560 × 1440. `main` (`aac0ad8`'s build in a scratch worktree) and the branch, alternated, two runs each. Each build uses its own DLL (the branch's core adds the looks to every snapshot). Values are run 1 / run 2.

| Segment | `main` avg fps | branch avg fps | `main` 1% low | branch 1% low | `main` snapshot ms | branch snapshot ms | `main` GPU ms | branch GPU ms |
|---|---|---|---|---|---|---|---|---|
| 1 season/s, homeland | 106.3/111.4 | 105.8/104.8 | 30.1/36.7 | 38.9/29.4 | 14.2/13.9 | 13.7/13.8 | 7.7/7.5 | 7.9/8.0 |
| 1 year/s, homeland | 107.1/110.4 | 104.7/104.8 | 35.3/41.5 | 39.9/42.0 | 14.5/14.4 | 14.3/14.4 | 7.7/7.5 | 8.0/8.0 |
| 3 years/s, homeland | 93.4/104.0 | 99.4/98.1 | 25.0/27.1 | 28.9/28.5 | 14.7/14.7 | 14.4/14.5 | 8.6/7.7 | 8.1/8.2 |
| 10 years/s, homeland | 95.5/97.7 | 93.9/94.4 | 23.5/25.8 | 23.4/27.8 | 14.6/14.7 | 14.4/14.7 | 8.3/8.1 | 8.4/8.4 |
| 30 years/s, homeland | 112.0/112.8 | 105.8/105.8 | 26.1/26.0 | 23.9/27.7 | 1.8/1.7 | 1.8/1.8 | 7.7/7.6 | 8.1/8.2 |
| 30 years/s, planet view | 179.6/176.9 | 176.7/175.9 | 67.0/66.6 | 63.8/62.8 | 1.5/1.4 | 1.5/1.5 | 4.9/4.9 | 4.9/4.9 |
| 1 year/s, rain armed | 108.9/108.7 | 105.9/101.4 | 34.8/33.4 | 42.2/27.9 | 14.2/14.2 | 14.0/14.0 | 7.5/7.4 | 7.8/8.0 |
| 1 year/s, river tool armed | 104.1/109.3 | 103.3/103.5 | 27.2/31.3 | 27.7/32.3 | 14.7/14.3 | 14.2/14.3 | 7.7/7.5 | 8.0/8.0 |
| 1 year/s, close-up | 117.5/114.3 | 109.2/109.2 | 34.3/27.6 | 32.8/37.1 | 14.6/14.7 | 14.4/14.5 | 7.0/7.0 | 7.6/7.6 |
| 1 year/s, regional | 107.1/107.3 | 101.7/100.8 | 31.6/40.6 | 35.5/32.0 | 14.5/14.6 | 14.4/14.5 | 7.7/7.8 | 8.2/8.2 |

- **The new cost is GPU time:** 0.3 to 0.6 ms a frame on the near views (most at close range, 0.6 ms), none from orbit. The average frame rate falls about 2 to 6%, and the regional view falls from 107 to 101 fps.
- **The snapshot build is unchanged** (about 14 ms either way). Working out the looks in the sim thread does not show.
- **The 1% lows are inherited.** On this save both builds sit at 23 to 42 fps on every near segment, and the run-to-run spread (for example 30.1 against 36.7 on `main`) is larger than any difference between the builds. The lows come from the 14 ms snapshot build of a 192-village, seven-people world, which `main` pays too. This sprint neither caused it nor addressed it.
- **No optimisation rounds were run.** The close-range fade of the ground tint landed after these runs; it adds one `smoothstep` to the ground shader.

## What was not done

- **No new player has seen the recognition stills.** The developer reading above is not a substitute.
- **The field pattern does not read at the regional zoom.** At 0.08 a pixel is about a kilometre, the width of a strip. It reads at the middle zoom and close up.
- **For deuteranopes, regional identity rests on lightness alone.**
- **The far clusters' colours (beyond 560 km) were not captured.**
- **Trim lightness crowds toward light.** Five of the seven peoples have trim lightness of 0.94 or more, so lightness separates fewer peoples than it could. A wider spread at the root, or a drift that also pulls toward the middle, would help greyscale and colour-blind players.
- **Roads have no style per people.** The brief listed road pattern; routes join two peoples, and the sprint left roads as they were.
- **The territory overlay's colours are still a fixed palette by people id,** unrelated to the people's own colours. Tying them together is a choice for the owner: it would make the overlay agree with the land, but kin would then share near-identical overlay colours.

## Hooks for later sprints

- **Faith:** `PeopleLook.faith` in the core (always −1) and the marked hook in `places_view.gd`'s shrine placement. A shrine form or trim motif per belief goes there, read through `people_look`'s rows like the trim.
- **Ruins:** a ruin keeps its builders' look. The people id of the village that stood there (the mark's `people`) can go in a ruin item's seed with `STYLED`, so ruins take their builders' wall and roof colours and, by `roof_from`, their roof form.
- **Later peoples:** new peoples take a look the moment they exist. The stranger rule covers any number of peoples in contact, and `people_look` holds 1,024 ids before wrapping.
