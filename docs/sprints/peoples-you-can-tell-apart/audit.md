# Peoples You Can Tell Apart: the audit of `main`

The "before" for [the sprint](../peoples-you-can-tell-apart.md): what the game at `aac0ad8` already shows of one people against another, at close, middle and regional range, labels off.

## Conditions

| | |
|---|---|
| Source commit | `aac0ad8` (`main`, "Refocus development guidance and simplify society rules (#50)"), built in a scratch worktree, clean |
| Engine | Godot 4.7.2 stable, Vulkan 1.4 Forward+, graphics preset High (`--graphics=2`) |
| Window | windowed, 1920 x 1080, vsync off |
| Hardware | AMD Ryzen 7 7800X3D (8 cores), AMD Radeon RX 9070 XT, 31 GB RAM, Windows 11 Home |
| History | `sim/tests/sim/look_history_test.cpp`: world seed 22, presets on, committed and watched from the start of Part 2 with no player commands, at the top speed, attention off; saved paused |
| Save used | `peoples_apart_y1100.societas`, year 1100, 10,290,733 bytes (LFS), SHA-256 `8b28a64c4f7121e54c14a76962a27d0496c0b2dcf67061f148985b82536dd95d` |
| Other saves (not committed; `tools/peoples-apart.ps1` rewrites them) | `peoples_apart_y600.societas` (10,174,936 bytes, `07a7ae27a6eb2c22dd9dadd6ef6cd4493ae0a60e59e1ecf994fffe85ffabe08c`, 3 peoples), `peoples_apart_y900.societas` (10,240,400 bytes, `c71342b54e43fc4ba2d388417bb36f5f0ae1dcd64aab1a8f6f554c7669926cdb`, 4 peoples) |

### Why seed 22, not the default seed 1

The default world (seed 1) stays **one people for 2,500 years** at `aac0ad8`: its 192 villages (the cap) fill the known land and no cluster is out of touch long enough to part. Sprint 9's history for seed 1 (peoples parting by year 100 to 510) no longer holds since #50 made every group keep to the known land's 1,500 km (`past_known_edge` no longer takes the group). Seeds 1 to 8 were surveyed to year 2500, seeds 17 to 80 to year 1200 and seeds 9 to 16 to year 900 (seed 10 held two peoples at year 595): of seeds 17 to 80, only 22, 28, 45, 53, 54 and 74 ever hold more than one people, and only seed 22 reaches seven. A watcher who wants peoples therefore gets them on this world and rarely on others; the sprint's visual work must be shown on seed 22.

### The world at year 1100

Seven peoples, 192 villages, 13 contacts. Population, villages and way of life from the save; contacts from the native generator's print (`familiar` is the go-between and trade-talk measure, 0 to 1; `carried` is food carried both ways in the last full year; `cost` is days of travel on easy ground).

| People | Parent | Founded | Villages | Population | Way | Practices (year first used, learned from) |
|---|---|---|---|---|---|---|
| 0 | none | 0 | 144 | 712,889 | farmers | granaries (355), canals (370), plough (381), palisades (919), all its own |
| 1 | 0 | 188 | 9 | 53,915 | farmers | granaries (318, own), canals (306, own), plough (956, own) |
| 2 | 0 | 457 | 1 | 9,020 | farmers | granaries (457, own people 0), plough (462, from 1) |
| 3 | 1 | 878 | 25 | 142,495 | farmers | granaries (878, from 1), canals (878, from 1), plough (878, from 0), palisades (907, from 1) |
| 4 | 1 | 914 | 11 | 22,953 | farmers | granaries, canals, plough, palisades (all 914, from 1) |
| 5 | 1 | 972 | 1 | 357 | hunters and gatherers | none |
| 6 | 1 | 1026 | 1 | 304 | farmers | granaries (1028, from 1) |

Relations the sprint needs:

- **Two sharing a parent**: 3 and 4 (parent 1, parted 36 years apart; 5 and 6 are also children of 1), and 1 and 2 (parent 0). 3 and 4 are the main pair: 25 and 11 villages, the same parent, the same four practices learned from it.
- **One in heavy contact**: 0 and 1: met year 188, trade ever since, familiar 1.00, 1,464 food carried in the last year over a 1.7-day route (the busiest route by far). 1 and 3 (587, 1.6 days) and 2 and 3 (504, 4.2 days) also trade heavily. 0-3, 0-4 and 3-4 are at raiding state (familiar 1.00 but no trade now).
- **One isolated**: 5 (the hunter-gatherers: one village of 357, never traded: familiar 0.00 with both neighbours, routes of 13.2 and 17.5 days). 6 is nearly as apart (one village; familiar 0.27 with 0, 0.03 with 1, but it trades with 3). 2 has one village and reaches only 3 by a trading route; 0-2 is no longer current. Isolation here means few contacts and no trade, not distance: every people is within 20 days of another.

## Captures

All with labels, voices, the interface, route lines, trade lines, territory tint and outline hidden (`look_shots.gd` reuses `landscape_shots.gd`'s hiding), the old-village-site overlay (sprint 8's bare-ground discs, footings and paths) hidden too, scenery streamed in and the frame settled. Each people's main town is its village with most people. Camera: heading 20 degrees; distances in planet radii as in `a-richer-landscape/camera-reference.json`.

Run: `tools/peoples-apart.ps1 -Shots <dir> -Save docs/sprints/peoples-you-can-tell-apart/peoples_apart_y1100.societas -NoBuild`, or by hand:

```
godot --path game --resolution 1920x1080 --graphics=2 -- --look-shots=<dir> --save=<save> --stage=audit
godot --path game --resolution 1920x1080 --graphics=2 -- --look-shots=<dir> --save=<save> --stage=recognition
```

| Stills | Camera | Count |
|---|---|---|
| `people<id>_close` | 0.008, tilt 45 | 7 |
| `people<id>_mid` | 0.03, tilt 52 | 7 |
| `people<id>_regional` | 0.08, tilt 62 | 7 |
| `overlay_regional` | people 0's main town, 0.08, tilt 62, territory tint on | 1 |
| `meet_0_1`, `meet_1_3`, `meet_2_3`, `meet_3_6` | midpoint of the two peoples' nearest villages, 0.08, tilt 62, no overlays | 4 |

`shots_audit.json` and `shots_recognition.json` hold, per still, its camera, the peoples visible (villages within the view's distance of its centre) and their villages, and the simulation's grouping (`villages_by_people`), apart from the stills. The full set is 28 PNGs (about 3 MB each, not committed); `before-*.jpg` here (1536 x 864, quality 72 to 82) are a curated 12.

Committed stills: `before-people0_close`, `before-people3_close`, `before-people0_mid`, `before-people2_mid`, `before-people4_mid`, `before-people0_regional`, `before-people4_regional`, `before-people6_regional`, `before-overlay_regional`, `before-meet_0_1`, `before-meet_1_3`, `before-meet_2_3`.

## Findings

### What already differs

- **The land, not the people.** Each town takes the biome palette: ground tone, tree kinds, wall and roof tones from `scenery_palette`. Between towns this is the strongest visible difference at every zoom (people 0's forest town beside people 3's grass-and-field town; people 2's dry plain). Two peoples on the same land look the same.
- **Culture practices, where used and shown** (`practices` and `stone` bits per village, used by `places_view.gd`):
  - Palisades: a timber ring (red-brown) or, for a village short of timber, a stone ring (grey). In `before-people3_close` and `before-people4_mid` the rings are the clearest mark of a people at middle range. People 0 has palisades since year 919 but its main town (and most of its 144 villages) show none: not every village of a people shows its practice.
  - Granaries, canals, the plough and drying racks add works in the villages that use them. These are close-range details; I did not trace each in the stills, and none marks a people at middle or regional range.
- **The territory overlay**, when switched on (`before-overlay_regional`): hex cells tinted by people (a tan and a blue region in this still) with an outline and hatching where peoples share ground. It is the only place where the regional view says where one people ends. It is a player-chosen overlay and it covers the land.
- **Size and state**, not identity: town size and level (hut count, hall), crops by season, ruins and marks.

### What does not differ

- **Buildings.** The same models and the same wall and roof colours (apart from the biome palette) for every people: gable huts, gable cottages and storehouses, timber houses, one hall, the red-and-white market stall and small red pennants. No roof form, wall material or trim colour belongs to a people. A town of people 1 beside a town of its daughter 3 or its trading partner 0 cannot be told by its houses at any zoom.
- **Colour at the regional zoom.** At 0.08 the places draw as small pale clearings with a few coloured specks (huts, fields, the stall's red); no colour or silhouette belongs to a people (`before-people0_regional`, `before-people4_regional`, `before-people6_regional`). The settlement cluster beyond that range is the same for all. The only things that vary there are the land and, if present, rings.
- **Fields.** One crop plot form (small coloured plots and green strips) for every people; the plough and canals do not change the pattern.
- **Roads and routes.** The same white road line and the same bridges and boats for every people.
- **Banners and flags.** One red pennant style; no people's colours.
- **Ancestry and contact.** Nothing in a daughter's look keeps its parent's (3 and 4 look no more alike than 3 and a stranger), and nothing a people borrows (practice learned from a trading partner, a word) shows apart from the practice's own works.
- **Isolated peoples.** People 5 (hunters, one village) shows as a few huts in the forest at close range (`people5_close`), a camp with no model that tells of its way of life beyond hut count.

### Recognition test (state of the baseline)

Not run with a new player. Protocol for it: show `meet_*.png` and the `people*_regional.png` stills with the names and the JSON withheld; ask the player to circle towns that belong together and say why; compare with `villages_by_people` in `shots_recognition.json`. My own look at the four meeting stills at the baseline: the only cues for grouping were distance between villages and the land (forest, grass, dry plain), which agrees with the simulation's grouping only where a people holds its own region (people 4 beside people 0's forest is told apart by land, not by its people). Rings (palisades) split some towns from others but also split a people's own villages from each other.

### Caveats

- The tint, outline and hatching in `before-overlay_regional` are the existing territory presentation; I did not check which tint belongs to which people.
- The save is paused, so the same views follow from the same save. The stills here were captured once, in one run per stage after the final script fix; no repeat run has been compared pixel by pixel.
- The seed-22 history is a native generator output of `aac0ad8`'s rules; a rule change in the sprint's sim code (only a `look` field and the view) must not change it, since `look` is not saved.
