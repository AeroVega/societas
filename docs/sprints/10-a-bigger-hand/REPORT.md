# Sprint 10 report: a bigger hand

Pull request: [#23](https://github.com/AeroVega/societas/pull/23)

The brief is [10-a-bigger-hand.md](../10-a-bigger-hand.md); the plan, with a record of each phase, is [10-a-bigger-hand-plan.md](../10-a-bigger-hand-plan.md). Every rule and number below is also in the decision log of [technical-design.md](../../technical-design.md). The pull request was ready for review when this report was written; it is now merged into `main` (`d9f5621`).

Branch `t3/ingest-kickoff-prompt`, from `main` at `2e9e59b`. Baseline commit `2e9e59b`; the final commit is the pull request's head.

**Baseline, and how it differs from the brief.** The brief says Sprint 9's PR is open; in the checked-out tree it is merged (`9d5ad9d`), and a graphics upgrade came after it (`2e9e59b`, PR #21: triplanar terrain, cartographic overlays, the lighting stack). So this sprint's "before" is that upgraded view, not the one in Sprint 9's report. At baseline 218 of 220 native tests passed; the two tick-budget tests failed (36.9 and 37.9 ms against 33), as Sprint 9 recorded.

## Summary

1. **The land reads.** Relief shading lit from the screen's upper left, contour lines from the simulation's own heights, the land's cover drawn as patterns (forest crowns, grass, bushes, desert ripples), fields as parcels around the villages that farm them, herds as speck clusters around herding camps, rivers in blue. The hex board is gone unless a tool that works on districts is armed.
2. **Shape the land (E).** Raise or cut one district and, by half as much, its ring (X flips it, [ and ] set 25 to 200 m). It costs mana by the ground moved (area times height); the same change in small strokes costs the same, and raising then cutting back costs twice. Local whatever the mana: within 500 m of Part 1's height, never into the sea, only in the known land, at most 80 districts changed in all. The simulation rebuilds rivers, yields and travel from the new heights; people decide what to do with it.
3. **Lay bare salt (T).** Only in a closed hollow in dry country (Part 1's drainage and climate say so); refused, free, with the reason, anywhere else. 15 mana. It becomes a salt source like a dry lake's shore; nobody is given it.
4. **What came of it is told and traced back**: a route between peoples through the changed ground, a village founded on it, trouble where it turned a river's water, the first use of salt. Where nothing has happened, the pointer says so.

The roughest parts:

- **Nobody has played it.** See "Playtest record".
- **On the default world the pass has nothing to open.** Its high country is a broad plateau that routes already go around; no crossing within the brush's reach is blocked. A notch there saves at most about 2 days on a route. The pass that opens contact is proven natively on made-up land, not on the default world. The raised floodplain turned its river away; nobody settled it in forty years.
- **The salt lies unused.** The default world's 24 eligible hollows are 830 to 1,080 km from the homeland in country with under 140 mm of rain; nobody lives near them. Use is proven natively.

- **Frame rate**: no change at the 1% low beyond run-to-run noise; the average is about 4% lower in three of four comparisons. The baseline already missed 60 fps at the 1% low in most Part 2 segments. See "Performance".

## A readable land

The same save (the default world, seed 1, year 511), cameras and 2560 × 1417 window, before (`2e9e59b`) and after. The homeland, regional:

![Before: the homeland, regional](before_home_regional.png)

![After: the homeland, regional](after_home_regional.png)

Close up, and the high country to the north-west:

![Before: close up](before_home_close.png)

![After: close up](after_home_close.png)

![Before: the high country](before_high_regional.png)

![After: the high country](after_high_regional.png)

The Dadeim's dry plain, where people herd: `before_dry_close.png`, `after_dry_close.png` (and the regional pair).

What changed: the hex board is gone (it comes back while a tool that works on districts is armed); contour lines ring the plateau's rise, darker every 1,000 m; slopes shade from a light fixed to the screen's upper left, so relief reads at any hour of the planet's day; fields are parcels in blocks around the villages that farm them, thinning outward; forest has crowns, grassland is paler and smoother, dry land has bushes or ripples; herding camps have clusters of dark specks on grazed ground; rivers are blue (they read black before, once drawn).

Each part, off and on, from the same view (`relief_high_close_off.png`, `_relief.png`, `_all.png`; `relief_home_regional_off.png`, `_all.png`):

![The high country, everything off](relief_high_close_off.png)

![The high country, everything on](relief_high_close_all.png)

Nothing here is drawn that the simulation doesn't hold: the contours are the cells' heights, the shading is the terrain mesh, fields follow each farming village's worked share, herds each herding camp's stocking. Omitted on purpose: trees and animals as models (they'd imply individuals and cost draw calls), a herd's species or size, which fields lie fallow (the simulation keeps a share, not fields).

## Shape the land

The hills 110 km north-west of the homeland, armed (lower, 200 m): the districts it would move, the crossing before and after, the cost, the districts used of 80.

![The brush armed](notch_preview.png)

Three strokes (9.8, 11.3 and 9.4 mana): the centre from 1,697 m to 1,197 m, the crossing from 2.8 to 1.7 days. From above, before and after; then regional:

![Before, from above](notch_before_top.png)

![After, from above](notch_after_top.png)

![After, regional](notch_after_regional.png)

Forty years later (a year a second), the pointer on it: "Cut down by 500 m … Crossing its centre: 1.7 days, was 2.8 · No route or new village has used it yet (checked every year)". A river now runs down through the cut: the water found the new low ground.

![Forty years later](notch_later_tip.png)

Higher ground on the floodplain 90 km east of the homeland, by the coast (two strokes up, 13.3 mana each, 11 m to 411 m), before and after, from above:

![Before](refuge_before_top.png)

![After](refuge_after_top.png)

Nobody built on it in forty years. But the water it turned did something: at year 550 a dry year at the river valley 130 km north-east is traced back to it in the record ("Because of: Ground raised at the river valley 90 km east of the homeland (year 511) … Since the ground was raised at the coast 90 km east …, their river gathers water from other land: its dry years follow that land's rain").

![The record](record.png)

**Checked natively** (`sim/tests/sim/land_tools_test.cpp`):

| Case | Result |
| --- | --- |
| One stroke: footprint, heights, cost, record, warmth | 7 districts; centre +100, ring +50; cost = Σ area × change ÷ 40,000 exactly; one Ground entry; 0.65 °C cooler |
| The same change in strokes of 100, 50 + 50, 4 × 25 m | Same land, same mana (to 1e-9) |
| Raise 100 then cut 100 | Land as before; mana paid twice |
| Not enough mana; the sea; beyond the known land; a preview alone | Nothing changes (land, warmth, mana, the society's bytes) |
| Raised again and again | Stops 500 m above Part 1's height (third stroke limited) |
| Cut down near the sea | Stops 5 m above it; no district turns from land to sea |
| Strokes all over a 1,600 km known land | Never more than 80 districts changed; changed ground can still be changed back |
| A ridge cut twice | Its crossing is quicker, the preview's days equal the land's, the drainage equals one built from scratch on the new heights, 2.6 °C warmer |
| Through the simulation (level 7) | Charged once; saved and reopened, the state hash equal and still equal 25 years on; replayed from seed and commands, equal |
| A ridge two districts thick between two peoples 2,900 km apart | Route 25.4 days (no contact); one district cut: 22.7 days, under the 24-day contact threshold; they meet along a route through the cut, "A way through the cut" is told and traces back to the stroke; without the cut they never meet |
| Raised in a river's way | Its flow falls by more than half (the river goes round); the stroke keeps the district as one whose water it turned; saved and loaded with it |

**On the default world** (`sim/tests/sim/land_scale_test.cpp`, diagnostics, edit against no edit for 150 years from year 300): notches at the hills 300 km north and 110 km north-west, and raised ground on the floodplain 90 km east. No route or village used any of them; the histories diverged (other hunger, other moves), as any change does, but nothing traced back to the strokes except the water. Raising the floodplain district by 500 m took its river off it; 18 months later hunger drove people from the next valley.

## Lay bare salt

Refused in the homeland's valley, free, with the reason ("Water drains away from here toward the sea: no closed hollow holds it … 2,016 mm of rain a year"):

![Refused](salt_refused.png)

Supported in a dry basin 830 km west: "A closed hollow 5 m below its rim in dry country (84 mm of rain a year, and the air could take back 1,418 mm): water that reaches it leaves only into the air, and leaves its salt behind. The nearest village is 490 km away."

![Supported](salt_preview.png)

Laid bare (15 mana), the mark, and what the pointer on it says forty years later: nobody beside it uses it.

![The salt, forty years on](salt_after_tip.png)

**Checked natively**: a dry closed hollow (150 mm of rain, hot) is supported, with its reason; a wet hollow (a fresh lake), open dry ground, the sea and a coast are refused, free, and nothing is made; laid bare, it is a salt source, refused a second time, kept through save and load; a village beside it uses it within two years, and "Salt from …" traces back to the reveal; the same salt with no village near stays unused for 30 years and nothing says otherwise; ground the player dug, or reshaped beside a real hollow, can't be revealed (the brush can't make salt).

**On the default world**: 24 districts are eligible, all 830 to 1,080 km west and north-west in basins with 85 to 135 mm of rain; 314 coastal districts within 1,500 km are refused as already salt.

## What it costs

Rain costs 10, clear skies 8, moving a river 40. A 100 m stroke on flat land costs about 7.8 mana; the three-stroke notch above cost 30.5, the raised ground 26.6. Laying bare salt costs 15 and only when it works. The walkthrough's year-510 save holds 250 mana.

## How it was checked

| What | How | Result |
| --- | --- | --- |
| Native tests | `build/sim_tests`, run alone on the final build | 231 cases, all pass (32 diagnostics skipped), including both tick-budget tests |
| Sprint 10's cases | 11 new native tests in `sim/tests/sim/land_tools_test.cpp` | All pass |
| Default-world scale and response | Diagnostics in `sim/tests/sim/land_scale_test.cpp` (`--no-skip`): ridges, barriers on seeds 1 to 6, notches that cross thresholds, edit against no edit, where salt is supported | Recorded in the plan's baseline and above |
| History unchanged without the tools | The walkthrough's generator on the new build | Same history as Sprint 9 (the Dadeim at 119.8, wars at 379, 453, 519) |
| Godot smoke and flow tests | `game/tests/smoke_test.gd`, then `--flow` (run from Bash; `tools/smoke-test.ps1` trips over Godot's stderr under Windows PowerShell 5.1) | Both pass, with new checks: five tools in the dock; the brush previews its districts and cost and shows at the dock; salt refused with its reason; previews and refusals cost no mana |
| Captures | `tools/a-bigger-hand.ps1 -Shots` (`game/scripts/land_shots.gd`: `land`, `relief`, `tools`); before from a worktree at `2e9e59b` with its own build and save | I looked at each and fixed what they showed (below) |
| Frame rate | `tools/benchmark.ps1 -Part2Only`, baseline and new alternating, twice each; `-Part2Save` on the year-510 save, once each | See "Performance" |
| A person at the keyboard | Not done | No one has played this build |

Fixed after looking at the captures: contour lines too faint on dark land; relief too weak with the light high overhead (now 35° up); field parcels scattered like confetti (now in blocks); herd specks one pixel wide; the close-up rivers black; the close-up terrain not rebuilt after a stroke (its key now includes the land's serial); a ring that dug the plain at a ridge's foot; the record's wording for a drought on a river the stroke sent more water into.

## Performance

`tools/benchmark.ps1` at 2560 × 1440, fullscreen, vsync off, on the reference machine. The baseline is `2e9e59b` built in a scratch worktree, with its own save; JSON files beside this report (`bench_base_*`, `bench_new_*`). Runs alternated: baseline, new, baseline, new, then the late save on each.

| | Baseline | New |
| --- | --- | --- |
| Standard Part 2 world, overall average | 122.9, 134.5 fps | 134.3, 128.5 fps |
| Standard Part 2 world, overall 1% low | 52.1, 57.8 fps | 56.9, 55.8 fps |
| 30 years a second, close up, 1% low | 49.4, 55.2 | 56.2, 53.9 |
| 30 years a second, planet view, 1% low | 47.4, 56.5 | 59.4, 53.7 |
| Late save (year 510), overall average | 136.7 fps | 131.8 fps |
| Late save, overall 1% low | 56.2 fps | 55.0 fps |
| Simulation tick (all segments) | 15.5 to 21.6 ms | 15.1 to 21.8 ms |

- **The 1% lows overlap** (the baseline's two runs differ by 5.7 fps); no regression shows beyond that noise.
- **The average is about 4% lower** in three of four comparisons (new run 1 was higher than baseline run 1): the patterns cost a few cellular-noise lookups a pixel on the land. Not profiled further.
- **Pre-existing shortfall**: the baseline misses 60 fps at the 1% low in most Part 2 segments (47 to 63), well below Sprint 9's own measurement (63 to 69) on the view before the graphics upgrade. That predates this sprint.
- The benchmark doesn't arm the new tools; a preview is worked out once a snapshot while one is armed (a few districts' heights and one crossing).
- **Native tick-budget tests**: run alternately, twice each, after the suite. Part 2 at 30 years a second: tick 19.5 and 19.6 ms on the baseline, 19.5 and 20.0 ms on the new build; snapshot with the view and a preview 25.1 to 27.6 ms on both. The baseline's first run missed by 0.3 ms (33.3 against 33); the other three passed. Part 1's tick: 22.4 ms on both. At the start of the sprint the baseline failed both (36.9 and 37.9 ms): these tests drift with the machine's day more than between builds.

## Playtest record

- **A person at the keyboard: none.** The play scene was driven by scripts: the headless flow test and the capture runs. The brief's questions ("What did you change? What did people do, if anything? How could you tell?") have no answers from a player yet.

## Known issues and limits

- **No one has played it.**
- **The default world gives the pass nothing to open** (see "Phase 3"); the opening is proven on made-up land. A world with a narrow range between peoples, made in Part 1, would test it in play; my one attempt (seed 1 with a ridge raised in Part 1 between the homeland and its dry plain) moved the dry plain 167 km at the commit, so it isn't the same world, and I dropped it.
- **A notch can make its own crossing slower** at first: the travel rule charges rough ground by the greatest height difference to any neighbour, so a cut district between higher neighbours is rough until the ring around it comes down too (one district: 1.2 → 1.5 days on the third stroke in one diagnostic).
- **The world fills to its 192-village cap by about year 300**, so later strokes rarely see a village founded on them; new villages after that come only from moves.
- **Rain doesn't follow the land**: a raised or cut district's normal warmth changes (6.5 °C a km), its rain doesn't (the simulation has no orographic rule to change it).
- **Herds are quiet**: dark speck clusters on paler grass, easy to take for the bushes drawn on dry land at a glance.
- **Field parcels read as tiles very close up**; the parcels are a stylised 2 by 1.3 km, larger than real early fields.
- **Some unused districts inside a people's outline draw as dark patches** close up (the people's tint leaves no-one's land untinted); that predates this sprint.
- **The Part 2 frame rate already missed 60 fps at the 1% low on the baseline** (after the graphics upgrade, PR #21); see "Performance".
- **Saves from Sprint 9 and earlier don't load** (version 11).

## For Connie to try

1. From PowerShell at the repository root: `tools/a-bigger-hand.ps1`. It builds, writes the walkthrough's save (the default world, seed 1, watching from the start of Part 2, year 510) and opens it paused. (A tool run: its saves and settings are kept apart from yours.)
2. Before touching anything, close up (G): point to the high ground and the low ground, to forest and to fields, to the herders' land. Then zoom out to the regional view and do it again.
3. Press E (shape the land). Point at the hills about 110 km north-west of the homeland; X switches to lower, ] to 200 m. Read the card, then click three times. Can you see what you changed? Rest the pointer on it.
4. Press E again, X to raise, and click twice on the floodplain 90 km east of the homeland, by the coast. Watch the rivers.
5. Press T (lay bare salt) and point at the homeland's valley: it is refused, and says why; nothing is paid. Then turn the view to the dry plain about 830 km west (the far side of the high country) and lay bare the salt there.
6. Let time run (a year a second) for a few decades, then rest the pointer on the changed ground and on the salt, and open the record (Y).
7. The brief's questions, for you or a player given only steps 1 to 6: What did you change? What did people do, if anything? How could you tell?
